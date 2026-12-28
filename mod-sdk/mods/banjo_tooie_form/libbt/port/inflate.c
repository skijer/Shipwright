#include "generated/entrypoints.h"

#include <string.h>

#include "assets.h"

/* Raw DEFLATE (RFC 1951) decoder for the ROM's asset blobs; no zlib or gzip framing. */
#define MAX_CODE_BITS 15
#define LITERAL_LENGTH_CODES 288
#define DISTANCE_CODES 30
#define CODE_LENGTH_CODES 19
#define END_OF_BLOCK 256

typedef struct BitReader {
    const uint8_t* data;
    size_t size;
    size_t position;
    uint32_t buffer;
    int count;
    bool hasOverrun;
} BitReader;

typedef struct HuffmanTable {
    uint16_t lengthCounts[MAX_CODE_BITS + 1];
    uint16_t symbols[LITERAL_LENGTH_CODES];
} HuffmanTable;

typedef struct OutputWindow {
    uint8_t* data;
    size_t capacity;
    size_t length;
} OutputWindow;

static const uint16_t lengthBase[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const uint8_t lengthExtraBits[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};
static const uint16_t distanceBase[DISTANCE_CODES] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
};
static const uint8_t distanceExtraBits[DISTANCE_CODES] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};
static const uint8_t codeLengthOrder[CODE_LENGTH_CODES] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

static uint32_t ReadBits(BitReader* reader, int bitCount)
{
    while (reader->count < bitCount) {
        if (reader->position >= reader->size) {
            reader->hasOverrun = true;
            return 0;
        }
        reader->buffer |= (uint32_t)reader->data[reader->position++] << reader->count;
        reader->count += 8;
    }
    uint32_t value = reader->buffer & ((1u << bitCount) - 1u);
    reader->buffer >>= bitCount;
    reader->count -= bitCount;
    return value;
}

/* Returns false when the lengths over-subscribe the code space. */
static bool BuildHuffmanTable(HuffmanTable* table, const uint8_t* lengths, int symbolCount)
{
    uint16_t offsets[MAX_CODE_BITS + 1];
    memset(table->lengthCounts, 0, sizeof(table->lengthCounts));
    for (int symbol = 0; symbol < symbolCount; symbol++) {
        table->lengthCounts[lengths[symbol]]++;
    }
    int remaining = 1;
    for (int bits = 1; bits <= MAX_CODE_BITS; bits++) {
        remaining = (remaining << 1) - table->lengthCounts[bits];
        if (remaining < 0) {
            return false;
        }
    }
    offsets[1] = 0;
    for (int bits = 1; bits < MAX_CODE_BITS; bits++) {
        offsets[bits + 1] = offsets[bits] + table->lengthCounts[bits];
    }
    for (int symbol = 0; symbol < symbolCount; symbol++) {
        if (lengths[symbol] != 0) {
            table->symbols[offsets[lengths[symbol]]++] = (uint16_t)symbol;
        }
    }
    return true;
}

/* Canonical codes are read MSB-first one bit at a time; returns -1 on an invalid code. */
static int DecodeSymbol(BitReader* reader, const HuffmanTable* table)
{
    int code = 0;
    int first = 0;
    int index = 0;
    for (int bits = 1; bits <= MAX_CODE_BITS; bits++) {
        code |= (int)ReadBits(reader, 1);
        int count = table->lengthCounts[bits];
        if (code - first < count) {
            return table->symbols[index + code - first];
        }
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return -1;
}

static bool CopyStoredBlock(BitReader* reader, OutputWindow* output)
{
    reader->buffer = 0;
    reader->count = 0;
    if (reader->position + 4 > reader->size) {
        return false;
    }
    const uint8_t* header = reader->data + reader->position;
    uint16_t length = (uint16_t)(header[0] | (header[1] << 8));
    uint16_t complement = (uint16_t)(header[2] | (header[3] << 8));
    reader->position += 4;
    if ((uint16_t)~length != complement || reader->position + length > reader->size ||
        output->length + length > output->capacity) {
        return false;
    }
    memcpy(output->data + output->length, reader->data + reader->position, length);
    reader->position += length;
    output->length += length;
    return true;
}

static bool CopyMatch(OutputWindow* output, size_t distance, size_t length)
{
    if (distance > output->length || output->length + length > output->capacity) {
        return false;
    }
    uint8_t* destination = output->data + output->length;
    const uint8_t* source = destination - distance;
    for (size_t index = 0; index < length; index++) {
        destination[index] = source[index];
    }
    output->length += length;
    return true;
}

static bool InflateCodes(BitReader* reader, OutputWindow* output, const HuffmanTable* literals, const HuffmanTable* distances)
{
    for (;;) {
        int symbol = DecodeSymbol(reader, literals);
        if (symbol < 0 || reader->hasOverrun) {
            return false;
        }
        if (symbol < END_OF_BLOCK) {
            if (output->length >= output->capacity) {
                return false;
            }
            output->data[output->length++] = (uint8_t)symbol;
            continue;
        }
        if (symbol == END_OF_BLOCK) {
            return true;
        }
        int lengthCode = symbol - 257;
        if (lengthCode >= 29) {
            return false;
        }
        size_t length = lengthBase[lengthCode] + ReadBits(reader, lengthExtraBits[lengthCode]);
        int distanceCode = DecodeSymbol(reader, distances);
        if (distanceCode < 0 || distanceCode >= DISTANCE_CODES) {
            return false;
        }
        size_t distance = distanceBase[distanceCode] + ReadBits(reader, distanceExtraBits[distanceCode]);
        if (reader->hasOverrun || !CopyMatch(output, distance, length)) {
            return false;
        }
    }
}

static bool InflateFixedBlock(BitReader* reader, OutputWindow* output)
{
    static HuffmanTable literals;
    static HuffmanTable distances;
    static bool areTablesBuilt;
    if (!areTablesBuilt) {
        uint8_t lengths[LITERAL_LENGTH_CODES];
        memset(lengths, 8, 144);
        memset(lengths + 144, 9, 112);
        memset(lengths + 256, 7, 24);
        memset(lengths + 280, 8, 8);
        BuildHuffmanTable(&literals, lengths, LITERAL_LENGTH_CODES);
        memset(lengths, 5, DISTANCE_CODES);
        BuildHuffmanTable(&distances, lengths, DISTANCE_CODES);
        areTablesBuilt = true;
    }
    return InflateCodes(reader, output, &literals, &distances);
}

static bool ReadCodeLengths(BitReader* reader, const HuffmanTable* codeLengthTable, uint8_t* lengths, int total)
{
    int index = 0;
    while (index < total) {
        int symbol = DecodeSymbol(reader, codeLengthTable);
        if (symbol < 0 || reader->hasOverrun) {
            return false;
        }
        if (symbol < 16) {
            lengths[index++] = (uint8_t)symbol;
            continue;
        }
        uint8_t repeated = 0;
        uint32_t repeatCount;
        if (symbol == 16) {
            if (index == 0) {
                return false;
            }
            repeated = lengths[index - 1];
            repeatCount = 3 + ReadBits(reader, 2);
        } else if (symbol == 17) {
            repeatCount = 3 + ReadBits(reader, 3);
        } else {
            repeatCount = 11 + ReadBits(reader, 7);
        }
        if (index + (int)repeatCount > total) {
            return false;
        }
        memset(lengths + index, repeated, repeatCount);
        index += (int)repeatCount;
    }
    return true;
}

static bool InflateDynamicBlock(BitReader* reader, OutputWindow* output)
{
    int literalCount = (int)ReadBits(reader, 5) + 257;
    int distanceCount = (int)ReadBits(reader, 5) + 1;
    int codeLengthCount = (int)ReadBits(reader, 4) + 4;
    if (literalCount > LITERAL_LENGTH_CODES || distanceCount > DISTANCE_CODES) {
        return false;
    }
    uint8_t lengths[LITERAL_LENGTH_CODES + DISTANCE_CODES];
    memset(lengths, 0, CODE_LENGTH_CODES);
    for (int index = 0; index < codeLengthCount; index++) {
        lengths[codeLengthOrder[index]] = (uint8_t)ReadBits(reader, 3);
    }
    HuffmanTable codeLengthTable;
    if (!BuildHuffmanTable(&codeLengthTable, lengths, CODE_LENGTH_CODES)) {
        return false;
    }
    if (!ReadCodeLengths(reader, &codeLengthTable, lengths, literalCount + distanceCount)) {
        return false;
    }
    HuffmanTable literals;
    HuffmanTable distances;
    if (!BuildHuffmanTable(&literals, lengths, literalCount) ||
        !BuildHuffmanTable(&distances, lengths + literalCount, distanceCount)) {
        return false;
    }
    return InflateCodes(reader, output, &literals, &distances);
}

size_t InflateRaw(const uint8_t* source, size_t sourceSize, uint8_t* destination, size_t capacity)
{
    BitReader reader = { source, sourceSize, 0, 0, 0, false };
    OutputWindow output = { destination, capacity, 0 };
    bool isLastBlock = false;
    while (!isLastBlock) {
        isLastBlock = ReadBits(&reader, 1) != 0;
        uint32_t blockType = ReadBits(&reader, 2);
        bool isDecoded;
        switch (blockType) {
            case 0:
                isDecoded = CopyStoredBlock(&reader, &output);
                break;
            case 1:
                isDecoded = InflateFixedBlock(&reader, &output);
                break;
            case 2:
                isDecoded = InflateDynamicBlock(&reader, &output);
                break;
            default:
                isDecoded = false;
                break;
        }
        if (!isDecoded || reader.hasOverrun) {
            return 0;
        }
    }
    return output.length;
}
