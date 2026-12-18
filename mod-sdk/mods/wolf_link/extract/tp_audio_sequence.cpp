// Walks JASSeqParser bytecode with every register holding the set of values it could have, forking at branches.
#include "tp_audio_sequence.h"

#include <algorithm>
#include <array>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <utility>

namespace TpAudio::Detail {

namespace {

using ValueSet = std::vector<uint32_t>;
using PortTable = std::map<uint8_t, ValueSet>;

constexpr size_t MaxValueCount = 256;
// Real sound effects take under 200 steps; the caps only bound the work a corrupt disc can cause.
constexpr size_t MaxStepCount = 20000;
constexpr size_t MaxPendingPathCount = 4096;
constexpr size_t MaxTrackCount = 64;
constexpr size_t MaxParameterCount = 5;
constexpr uint8_t ConditionRegister = 3;
constexpr uint8_t InitialLastKey = 60;

enum class Command : uint8_t {
    Ignore,
    NoteOn,
    Note,
    SetLastNote,
    OpenTrack,
    Call,
    CallIf,
    Return,
    ReturnIf,
    Jump,
    JumpIf,
    JumpTable,
    CallTable,
    LoopStart,
    LoopEnd,
    ReadPort,
    WritePort,
    CheckPort,
    ChildWritePort,
    ParentReadPort,
    ChildReadPort,
    LoadRegister,
    OperateRegister,
    NegateRegister,
    LoadRegisterFromTable,
    BankProgram,
    Bank,
    Program,
    Wait,
    SyncCpu,
    Stop,
};

enum class ParameterType : uint8_t { Byte, Short, Address, Register };

struct CommandInfo {
    uint8_t opcode;
    Command command;
    uint8_t parameterCount;
    uint16_t parameterTypes;
};

// JASSeqParser::sCmdInfo: parameter count, then two bits of ParameterType per parameter.
constexpr std::array<CommandInfo, 56> CommandTable = { {
    { 0xB1, Command::NoteOn, 3, 0x000 },
    { 0xB2, Command::Ignore, 1, 0x000 },
    { 0xB3, Command::Note, 4, 0x040 },
    { 0xB4, Command::SetLastNote, 1, 0x000 },
    { 0xB8, Command::Ignore, 2, 0x000 },
    { 0xB9, Command::Ignore, 2, 0x004 },
    { 0xBA, Command::Ignore, 3, 0x010 },
    { 0xBB, Command::Ignore, 3, 0x014 },
    { 0xC1, Command::OpenTrack, 2, 0x008 },
    { 0xC2, Command::Ignore, 1, 0x000 },
    { 0xC3, Command::Call, 1, 0x002 },
    { 0xC4, Command::CallIf, 2, 0x008 },
    { 0xC5, Command::Return, 0, 0x000 },
    { 0xC6, Command::ReturnIf, 1, 0x000 },
    { 0xC7, Command::Jump, 1, 0x002 },
    { 0xC8, Command::JumpIf, 2, 0x008 },
    { 0xC9, Command::JumpTable, 2, 0x00B },
    { 0xCA, Command::CallTable, 2, 0x00B },
    { 0xCB, Command::LoopStart, 1, 0x001 },
    { 0xCC, Command::LoopEnd, 0, 0x000 },
    { 0xD0, Command::ReadPort, 2, 0x000 },
    { 0xD1, Command::WritePort, 2, 0x00C },
    { 0xD2, Command::CheckPort, 1, 0x000 },
    { 0xD3, Command::CheckPort, 1, 0x000 },
    { 0xD4, Command::Ignore, 2, 0x00C },
    { 0xD5, Command::ChildWritePort, 2, 0x00C },
    { 0xD6, Command::ParentReadPort, 2, 0x000 },
    { 0xD7, Command::ChildReadPort, 2, 0x000 },
    { 0xD8, Command::LoadRegister, 2, 0x004 },
    { 0xD9, Command::OperateRegister, 3, 0x030 },
    { 0xDA, Command::OperateRegister, 3, 0x010 },
    { 0xDB, Command::NegateRegister, 2, 0x000 },
    { 0xDC, Command::LoadRegisterFromTable, 4, 0x0E0 },
    { 0xE0, Command::Ignore, 1, 0x001 },
    { 0xE1, Command::BankProgram, 1, 0x001 },
    { 0xE2, Command::Bank, 1, 0x000 },
    { 0xE3, Command::Program, 1, 0x000 },
    { 0xE7, Command::Ignore, 2, 0x004 },
    { 0xE8, Command::Ignore, 2, 0x008 },
    { 0xE9, Command::Ignore, 5, 0x155 },
    { 0xEA, Command::Ignore, 2, 0x004 },
    { 0xEB, Command::Ignore, 1, 0x000 },
    { 0xEC, Command::Ignore, 4, 0x055 },
    { 0xED, Command::Ignore, 1, 0x002 },
    { 0xF0, Command::Wait, 0, 0x000 },
    { 0xF1, Command::Ignore, 1, 0x000 },
    { 0xF3, Command::Ignore, 1, 0x002 },
    { 0xF4, Command::Ignore, 1, 0x001 },
    { 0xF5, Command::Ignore, 1, 0x001 },
    { 0xF6, Command::Ignore, 0, 0x000 },
    { 0xF7, Command::Ignore, 0, 0x000 },
    { 0xF8, Command::Ignore, 2, 0x004 },
    { 0xF9, Command::SyncCpu, 1, 0x001 },
    { 0xFD, Command::Stop, 0, 0x000 },
    { 0xFE, Command::Ignore, 0, 0x000 },
    { 0xFF, Command::Stop, 0, 0x000 },
} };

using Parameters = std::array<ValueSet, MaxParameterCount>;

struct Frame {
    uint32_t address;
    uint16_t loopCount;
};

struct Track {
    uint32_t cursor = 0;
    std::map<uint8_t, ValueSet> registers;
    uint8_t bank = 0;
    uint8_t program = 0;
    int32_t inheritedTranspose = 0;
    int32_t transpose = 0;
    ValueSet lastKey = { InitialLastKey };
    bool isTied = false;
    std::vector<Frame> stack;
    std::shared_ptr<PortTable> ports = std::make_shared<PortTable>();
    std::shared_ptr<PortTable> parentPorts;
    std::map<uint8_t, std::shared_ptr<PortTable>> childPorts;
};

const CommandInfo* FindCommand(uint8_t opcode) {
    for (const CommandInfo& info : CommandTable) {
        if (info.opcode == opcode) {
            return &info;
        }
    }
    return nullptr;
}

void NormalizeValues(ValueSet& values) {
    std::sort(values.begin(), values.end());
    values.erase(std::unique(values.begin(), values.end()), values.end());
    if (values.size() > MaxValueCount) {
        values.resize(MaxValueCount);
    }
}

ValueSet MakeValues(uint32_t value) {
    return { value };
}

ValueSet TruncateToRegister(const ValueSet& values) {
    ValueSet truncated;
    for (uint32_t value : values) {
        truncated.push_back(value & 0xFFFF);
    }
    NormalizeValues(truncated);
    return truncated;
}

void MergeValues(PortTable& ports, uint8_t port, const ValueSet& values) {
    ValueSet& merged = ports[port];
    merged.insert(merged.end(), values.begin(), values.end());
    NormalizeValues(merged);
}

ValueSet ReadPortValues(const PortTable* ports, uint32_t port) {
    if (ports == nullptr) {
        return MakeValues(0);
    }
    auto found = ports->find(static_cast<uint8_t>(port));
    return found == ports->end() ? MakeValues(0) : found->second;
}

int32_t GetTransposeTotal(const Track& track) {
    return track.inheritedTranspose + track.transpose;
}

// The last key is a u8 in JASTrack, so it wraps.
uint32_t TransposeLastKey(const Track& track, uint32_t key) {
    return (key + static_cast<uint32_t>(GetTransposeTotal(track))) & 0xFF;
}

ValueSet ReadRegister(const Track& track, uint32_t reg) {
    if (reg < 0x40) {
        auto found = track.registers.find(static_cast<uint8_t>(reg));
        return found == track.registers.end() ? MakeValues(0) : found->second;
    }
    if (reg < 0x50) {
        return ReadPortValues(track.ports.get(), reg - 0x40);
    }
    switch (reg) {
        case 0x63:
            return MakeValues(static_cast<uint32_t>(track.transpose));
        case 0x67:
            return MakeValues(track.bank);
        case 0x68:
            return MakeValues(track.program);
        default:
            return MakeValues(0);
    }
}

// JASSeqParser::writeReg: every write also lands in the condition register.
void WriteRegister(Track& track, uint32_t reg, const ValueSet& written) {
    ValueSet values = TruncateToRegister(written);
    track.registers[ConditionRegister] = values;
    if (reg < 0x40) {
        track.registers[static_cast<uint8_t>(reg)] = values;
        return;
    }
    if (reg < 0x50) {
        MergeValues(*track.ports, static_cast<uint8_t>(reg - 0x40), values);
        return;
    }
    switch (reg) {
        case 0x63:
            track.transpose = static_cast<int8_t>(values.front());
            break;
        case 0x67:
            track.bank = static_cast<uint8_t>(values.front());
            break;
        case 0x68:
            track.program = static_cast<uint8_t>(values.front());
            break;
        default:
            break;
    }
}

bool IsConditionMet(uint32_t condition, uint32_t value) {
    switch (condition) {
        case 0:
            return true;
        case 1:
            return value == 0;
        case 2:
            return value != 0;
        case 3:
            return value == 1;
        case 4:
            return value >= 0x8000;
        case 5:
            return value < 0x8000;
        default:
            return false;
    }
}

// cmdReg's random draw is (random >> 9) % operand, so each operand allows every value below it.
ValueSet DrawRandomValues(const ValueSet& operands) {
    ValueSet values;
    for (uint32_t operand : operands) {
        for (uint32_t value = 0; value < operand && value < MaxValueCount; value++) {
            values.push_back(value);
        }
    }
    if (values.empty()) {
        values.push_back(0);
    }
    NormalizeValues(values);
    return values;
}

bool ApplyOperation(uint32_t operation, uint32_t current, uint32_t operand, uint32_t& result) {
    switch (operation) {
        case 0:
            result = operand;
            return true;
        case 1:
            result = current + operand;
            return true;
        case 2:
        case 3:
            result = current - operand;
            return true;
        case 4:
            result = current * operand;
            return true;
        case 5:
            result = current & operand;
            return true;
        case 6:
            result = current | operand;
            return true;
        case 7:
            result = current ^ operand;
            return true;
        case 9:
            result = operand < 32 ? current << operand : 0;
            return true;
        case 10:
            result = operand < 32 ? current >> operand : 0;
            return true;
        default:
            return false;
    }
}

// JASSeqReader keeps calls and loops on one stack, and a return with nothing on it is ignored.
void TakeBranch(Track& track, Command command, uint32_t target) {
    switch (command) {
        case Command::Call:
        case Command::CallIf:
            track.stack.push_back({ track.cursor, 0 });
            track.cursor = target;
            break;
        case Command::Jump:
        case Command::JumpIf:
            track.cursor = target;
            break;
        default:
            if (!track.stack.empty()) {
                track.cursor = track.stack.back().address;
                track.stack.pop_back();
            }
            break;
    }
}

uint32_t ReadTableEntry(ByteView code, uint32_t offset, uint32_t width) {
    switch (width) {
        case 1:
            return code.ReadU8(offset);
        case 2:
            return code.ReadU16(offset);
        case 3:
            return code.ReadU24(offset);
        default:
            return code.ReadU32(offset);
    }
}

class SequenceExplorer {
  public:
    explicit SequenceExplorer(ByteView code) : code_(code) {
    }

    std::vector<Note> Explore(uint32_t start);

  private:
    void RunPath(Track track);
    bool Step(Track& track);
    bool ReadParameters(Track& track, const CommandInfo& info, uint16_t typeOverride, Parameters& parameters);
    bool Execute(Track& track, Command command, const Parameters& parameters);
    bool ExecuteBranch(Track& track, Command command, const Parameters& parameters);
    void ExecuteTable(const Track& track, Command command, const Parameters& parameters);
    void ExecuteLoopEnd(Track& track);
    void ExecuteOperation(Track& track, const Parameters& parameters);
    void ExecuteTableLoad(Track& track, const Parameters& parameters);
    void NegateRegister(Track& track, const Parameters& parameters);
    void OpenTrack(Track& track, const Parameters& parameters);
    void PlayNotes(const Track& track, const ValueSet& keys);
    void PlayGate(Track& track, const ValueSet& keys, uint32_t flags);
    void SkipVariableLength(Track& track);
    void QueuePath(Track&& track);
    bool IsVisited(const Track& track);

    ByteView code_;
    std::deque<Track> pendingTracks_;
    std::vector<Track> pendingPaths_;
    std::set<std::vector<uint32_t>> visitedStates_;
    std::vector<Note> notes_;
    size_t stepCount_ = 0;
    size_t trackCount_ = 0;
};

std::vector<Note> SequenceExplorer::Explore(uint32_t start) {
    Track root;
    root.cursor = start;
    pendingTracks_.push_back(std::move(root));
    trackCount_ = 1;
    while (!pendingTracks_.empty()) {
        pendingPaths_.push_back(std::move(pendingTracks_.front()));
        pendingTracks_.pop_front();
        while (!pendingPaths_.empty()) {
            Track path = std::move(pendingPaths_.back());
            pendingPaths_.pop_back();
            RunPath(std::move(path));
        }
    }
    return notes_;
}

void SequenceExplorer::RunPath(Track track) {
    while (stepCount_ < MaxStepCount && !IsVisited(track) && Step(track)) {
        stepCount_++;
    }
}

bool SequenceExplorer::Step(Track& track) {
    uint8_t opcode = code_.ReadU8(track.cursor++);
    if (opcode < 0x80) {
        uint8_t flags = code_.ReadU8(track.cursor);
        track.cursor += 2;
        if ((flags & 7) != 0) {
            PlayNotes(track, MakeValues(opcode));
            return true;
        }
        SkipVariableLength(track);
        PlayGate(track, MakeValues(opcode), flags);
        return true;
    }
    if ((opcode & 0xF0) == 0x80) {
        return true;
    }
    uint16_t typeOverride = 0;
    if ((opcode & 0xF0) == 0x90) {
        uint8_t mask = code_.ReadU8(track.cursor++);
        for (int i = 0; i <= (opcode & 7); i++) {
            if ((mask << i) & 0x80) {
                typeOverride |= static_cast<uint16_t>(3 << (2 * i));
            }
        }
        opcode = code_.ReadU8(track.cursor++);
    }
    if (opcode == 0xB0) {
        track.cursor++;
        return true;
    }
    const CommandInfo* info = FindCommand(opcode);
    if (info == nullptr) {
        return opcode >= 0xA0;
    }
    Parameters parameters;
    if (!ReadParameters(track, *info, typeOverride, parameters)) {
        return false;
    }
    return Execute(track, info->command, parameters);
}

bool SequenceExplorer::ReadParameters(Track& track, const CommandInfo& info, uint16_t typeOverride,
                                      Parameters& parameters) {
    uint16_t types = info.parameterTypes | typeOverride;
    for (uint8_t i = 0; i < info.parameterCount; i++, types >>= 2) {
        switch (static_cast<ParameterType>(types & 3)) {
            case ParameterType::Byte:
                parameters[i] = MakeValues(code_.ReadU8(track.cursor));
                track.cursor += 1;
                break;
            case ParameterType::Short:
                parameters[i] = MakeValues(code_.ReadU16(track.cursor));
                track.cursor += 2;
                break;
            case ParameterType::Address:
                parameters[i] = MakeValues(code_.ReadU24(track.cursor));
                track.cursor += 3;
                break;
            case ParameterType::Register:
                parameters[i] = ReadRegister(track, code_.ReadU8(track.cursor));
                track.cursor += 1;
                break;
            default:
                return false;
        }
    }
    return true;
}

bool SequenceExplorer::Execute(Track& track, Command command, const Parameters& parameters) {
    switch (command) {
        case Command::NoteOn:
            PlayNotes(track, parameters[0]);
            return true;
        case Command::Note:
            PlayGate(track, parameters[1], parameters[0].front());
            return true;
        case Command::SetLastNote:
            track.lastKey = MakeValues(TransposeLastKey(track, parameters[0].front()));
            return true;
        case Command::OpenTrack:
            OpenTrack(track, parameters);
            return true;
        case Command::Call:
        case Command::CallIf:
        case Command::Return:
        case Command::ReturnIf:
        case Command::Jump:
        case Command::JumpIf:
            return ExecuteBranch(track, command, parameters);
        case Command::JumpTable:
        case Command::CallTable:
            ExecuteTable(track, command, parameters);
            return false;
        case Command::LoopStart:
            track.stack.push_back({ track.cursor, static_cast<uint16_t>(parameters[0].front()) });
            return true;
        case Command::LoopEnd:
            ExecuteLoopEnd(track);
            return true;
        case Command::ReadPort:
            WriteRegister(track, parameters[1].front(), ReadPortValues(track.ports.get(), parameters[0].front()));
            return true;
        case Command::WritePort:
            MergeValues(*track.ports, static_cast<uint8_t>(parameters[0].front()), parameters[1]);
            return true;
        case Command::ChildWritePort: {
            auto child = track.childPorts.find(static_cast<uint8_t>(parameters[0].front() >> 4));
            if (child != track.childPorts.end()) {
                MergeValues(*child->second, static_cast<uint8_t>(parameters[0].front() & 0xF), parameters[1]);
            }
            return true;
        }
        case Command::ParentReadPort:
            WriteRegister(track, parameters[1].front(), ReadPortValues(track.parentPorts.get(), parameters[0].front()));
            return true;
        case Command::ChildReadPort:
            WriteRegister(track, parameters[1].front(), MakeValues(0));
            return true;
        case Command::CheckPort:
        case Command::SyncCpu:
            track.registers[ConditionRegister] = MakeValues(0);
            return true;
        case Command::LoadRegister:
            WriteRegister(track, parameters[0].front(), parameters[1]);
            return true;
        case Command::OperateRegister:
            ExecuteOperation(track, parameters);
            return true;
        case Command::NegateRegister:
            NegateRegister(track, parameters);
            return true;
        case Command::LoadRegisterFromTable:
            ExecuteTableLoad(track, parameters);
            return true;
        case Command::BankProgram:
            track.bank = static_cast<uint8_t>(parameters[0].front() >> 8);
            track.program = static_cast<uint8_t>(parameters[0].front());
            return true;
        case Command::Bank:
            track.bank = static_cast<uint8_t>(parameters[0].front());
            return true;
        case Command::Program:
            track.program = static_cast<uint8_t>(parameters[0].front());
            return true;
        case Command::Wait:
            SkipVariableLength(track);
            return true;
        case Command::Stop:
            return false;
        case Command::Ignore:
            return true;
        default:
            return false;
    }
}

bool SequenceExplorer::ExecuteBranch(Track& track, Command command, const Parameters& parameters) {
    bool isConditional = command == Command::CallIf || command == Command::ReturnIf || command == Command::JumpIf;
    bool canTake = !isConditional;
    bool canSkip = false;
    if (isConditional) {
        for (uint32_t value : ReadRegister(track, ConditionRegister)) {
            bool isMet = IsConditionMet(parameters[0].front(), value);
            canTake = canTake || isMet;
            canSkip = canSkip || !isMet;
        }
    }
    if (!canTake) {
        return true;
    }
    bool isReturn = command == Command::Return || command == Command::ReturnIf;
    uint32_t target = isReturn ? 0 : parameters[isConditional ? 1 : 0].front();
    if (!canSkip) {
        TakeBranch(track, command, target);
        return true;
    }
    Track taken = track;
    TakeBranch(taken, command, target);
    QueuePath(std::move(taken));
    return true;
}

void SequenceExplorer::ExecuteTable(const Track& track, Command command, const Parameters& parameters) {
    uint32_t table = parameters[1].front();
    for (uint32_t index : parameters[0]) {
        Track branch = track;
        if (command == Command::CallTable) {
            branch.stack.push_back({ branch.cursor, 0 });
        }
        branch.cursor = code_.ReadU24(table + 3 * index);
        QueuePath(std::move(branch));
    }
}

// JASSeqReader::loopEnd: a count of 0 or 1 falls through, a larger one repeats.
void SequenceExplorer::ExecuteLoopEnd(Track& track) {
    if (track.stack.empty()) {
        return;
    }
    Frame& frame = track.stack.back();
    if (frame.loopCount > 1) {
        frame.loopCount--;
        track.cursor = frame.address;
        return;
    }
    track.stack.pop_back();
}

void SequenceExplorer::ExecuteOperation(Track& track, const Parameters& parameters) {
    uint32_t operation = parameters[0].front();
    uint32_t reg = parameters[1].front();
    if (operation == 8) {
        WriteRegister(track, reg, DrawRandomValues(parameters[2]));
        return;
    }
    ValueSet results;
    for (uint32_t current : ReadRegister(track, reg)) {
        for (uint32_t operand : parameters[2]) {
            uint32_t result = 0;
            if (!ApplyOperation(operation, current, operand, result)) {
                return;
            }
            results.push_back(result);
        }
    }
    NormalizeValues(results);
    if (operation == 3) {
        reg = ConditionRegister;
    } else if (operation == 4) {
        reg = 0x21;
    }
    WriteRegister(track, reg, results);
}

void SequenceExplorer::ExecuteTableLoad(Track& track, const Parameters& parameters) {
    uint32_t width = 0;
    uint32_t stride = 0;
    switch (parameters[0].front()) {
        case 12:
            width = 1;
            stride = 1;
            break;
        case 13:
            width = 2;
            stride = 2;
            break;
        case 14:
            width = 3;
            stride = 3;
            break;
        case 15:
            width = 4;
            stride = 4;
            break;
        case 16:
            width = 4;
            stride = 1;
            break;
        default:
            return;
    }
    uint32_t table = parameters[2].front();
    ValueSet values;
    for (uint32_t index : parameters[3]) {
        uint32_t entry = table + index * stride;
        values.push_back(ReadTableEntry(code_, entry, width));
    }
    NormalizeValues(values);
    WriteRegister(track, parameters[1].front(), values);
}

// cmdRegUni knows a single operation, 11, which negates the register.
void SequenceExplorer::NegateRegister(Track& track, const Parameters& parameters) {
    if (parameters[0].front() != 11) {
        return;
    }
    ValueSet negated;
    for (uint32_t value : ReadRegister(track, parameters[1].front())) {
        negated.push_back(0u - value);
    }
    WriteRegister(track, parameters[1].front(), negated);
}

void SequenceExplorer::OpenTrack(Track& track, const Parameters& parameters) {
    if (trackCount_ >= MaxTrackCount) {
        return;
    }
    trackCount_++;
    Track child;
    child.cursor = parameters[1].front();
    child.bank = track.bank;
    child.program = track.program;
    child.inheritedTranspose = GetTransposeTotal(track);
    child.parentPorts = track.ports;
    track.childPorts[static_cast<uint8_t>(parameters[0].front())] = child.ports;
    pendingTracks_.push_back(std::move(child));
}

void SequenceExplorer::PlayNotes(const Track& track, const ValueSet& keys) {
    for (uint32_t key : keys) {
        notes_.push_back({ track.bank, track.program, static_cast<int32_t>(key) + GetTransposeTotal(track) });
    }
}

// JASTrack::gateOn: a tied gate only bends the playing wave, and a sweep starts from the last key.
void SequenceExplorer::PlayGate(Track& track, const ValueSet& keys, uint32_t flags) {
    bool isSweep = (flags & 0x80) != 0;
    if (!track.isTied) {
        int32_t transpose = isSweep ? 0 : GetTransposeTotal(track);
        for (uint32_t key : isSweep ? track.lastKey : keys) {
            notes_.push_back({ track.bank, track.program, static_cast<int32_t>(key) + transpose });
        }
    }
    track.isTied = (flags & 0x40) != 0;
    track.lastKey.clear();
    for (uint32_t key : keys) {
        track.lastKey.push_back(TransposeLastKey(track, key));
    }
    NormalizeValues(track.lastKey);
}

void SequenceExplorer::SkipVariableLength(Track& track) {
    if ((code_.ReadU8(track.cursor++) & 0x80) == 0) {
        return;
    }
    for (int i = 0; i < 3; i++) {
        if ((code_.ReadU8(track.cursor++) & 0x80) == 0) {
            return;
        }
    }
}

void SequenceExplorer::QueuePath(Track&& track) {
    if (pendingPaths_.size() < MaxPendingPathCount) {
        pendingPaths_.push_back(std::move(track));
    }
}

bool SequenceExplorer::IsVisited(const Track& track) {
    std::vector<uint32_t> state = { track.cursor,
                                    track.bank,
                                    track.program,
                                    static_cast<uint32_t>(track.inheritedTranspose),
                                    static_cast<uint32_t>(track.transpose),
                                    track.isTied ? 1u : 0u };
    state.insert(state.end(), track.lastKey.begin(), track.lastKey.end());
    for (const Frame& frame : track.stack) {
        state.push_back(frame.address);
        state.push_back(frame.loopCount);
    }
    for (const auto& [reg, values] : track.registers) {
        state.push_back(0x10000u | reg);
        state.insert(state.end(), values.begin(), values.end());
    }
    return !visitedStates_.insert(std::move(state)).second;
}

} // namespace

std::vector<Note> CollectSoundNotes(ByteView sequences, uint32_t start) {
    SequenceExplorer explorer(sequences);
    return explorer.Explore(start);
}

} // namespace TpAudio::Detail
