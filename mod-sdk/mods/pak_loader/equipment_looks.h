#pragma once
#include "appearance.h"
#include <string_view>

namespace pak {
// The pack look chosen for each custom equipment piece (Mods > Equipment). Swords and shields take a piece; tunics
// take a whole body and boots a body's shins and feet. Lists are read at draw time: mods load after pak_loader too.
class EquipmentLooks {
  public:
    void Build(Library& source) {
        library = &source;
        for (const auto& piece : source.pieces) {
            if (piece->kind == PieceKind::Sword) {
                swords.Add(piece->key, piece->label);
            } else if (piece->kind == PieceKind::Shield) {
                shields.Add(piece->key, piece->label);
            }
        }
        for (const auto& model : source.models) {
            std::string type = kBodyTypeLabels[BodyTypeOf(*model)];
            bodies.Add(model->key, Library::Describe(model->label, model->author) + " (" + type + ")");
        }
        swords.Finish();
        shields.Finish();
        bodies.Finish();
    }

    Piece* PieceFor(const char* equipKey) {
        return Resolve(equipKey).piece;
    }

    Model* BodyFor(const char* equipKey) {
        return Resolve(equipKey).body;
    }

    bool HasLook(const char* equipKey) {
        const Look& look = Resolve(equipKey);
        return look.piece != nullptr || look.body != nullptr;
    }

    void DrawRows() {
        ModUI_TextWrapped("Pack looks for custom equipment. A chosen look replaces the item's own model while it is "
                          "worn; boots take the chosen body's shins and feet.");
        ForEachDressable([this](const SOHCustomEquipDefinition& equip) { DrawRow(equip); });
    }

    void Reset() {
        ForEachDressable([](const SOHCustomEquipDefinition& equip) { CVarSetString(CVarName(equip.key).c_str(), ""); });
        looks.clear();
    }

  private:
    struct Look {
        Piece* piece = nullptr;
        Model* body = nullptr;
    };

    Library* library = nullptr;
    ChoiceList swords{ "The item's own model" };
    ChoiceList shields{ "The item's own model" };
    ChoiceList bodies{ "The item's own look" };
    std::map<std::string, Look, std::less<>> looks;

    // Dots in a CVar name nest it in the config file; equipment keys are dotted.
    static std::string CVarName(const char* equipKey) {
        std::string flatKey = equipKey;
        std::replace(flatKey.begin(), flatKey.end(), '.', '_');
        return "gMods.PakLoader.Look." + flatKey;
    }

    // Pause texts open with the item's name in red: "%rKite Shield&%w...".
    static std::string DisplayName(const SOHCustomEquipDefinition& equip) {
        std::string_view text = equip.pauseText != nullptr ? equip.pauseText : "";
        size_t start = text.rfind("%r", 0) == 0 ? 2 : 0;
        size_t end = text.find_first_of("&%^", start);
        std::string_view name = text.substr(start, end == std::string_view::npos ? end : end - start);
        return name.empty() ? std::string(equip.key) : std::string(name);
    }

    const ChoiceList* ChoicesFor(uint8_t slot) const {
        switch (slot) {
            case SOH_EQUIP_SLOT_SWORD:
                return &swords;
            case SOH_EQUIP_SLOT_SHIELD:
                return &shields;
            case SOH_EQUIP_SLOT_TUNIC:
            case SOH_EQUIP_SLOT_BOOTS:
                return &bodies;
            default:
                return nullptr;
        }
    }

    template <typename Visit> void ForEachDressable(Visit visit) const {
        uint32_t count = CustomEquipRegistry_GetCount();
        for (uint32_t index = 0; index < count; ++index) {
            const SOHCustomEquipDefinition* equip = CustomEquipRegistry_GetAt(index);
            if (equip != nullptr && ChoicesFor(equip->slot) != nullptr) {
                visit(*equip);
            }
        }
    }

    const Look& Resolve(const char* equipKey) {
        static const Look none;
        if (equipKey == nullptr || library == nullptr) {
            return none;
        }
        auto found = looks.find(std::string_view(equipKey));
        if (found != looks.end()) {
            return found->second;
        }
        const SOHCustomEquipDefinition* equip = CustomEquipRegistry_Find(equipKey);
        std::string chosen = CVarGetString(CVarName(equipKey).c_str(), "");
        Look look;
        if (equip != nullptr && !chosen.empty()) {
            bool wantsBody = equip->slot == SOH_EQUIP_SLOT_TUNIC || equip->slot == SOH_EQUIP_SLOT_BOOTS;
            look.piece = wantsBody ? nullptr : library->FindPiece(chosen);
            look.body = wantsBody ? library->Load(chosen) : nullptr;
        }
        return looks.emplace(equipKey, look).first->second;
    }

    void DrawRow(const SOHCustomEquipDefinition& equip) {
        const ChoiceList& choices = *ChoicesFor(equip.slot);
        std::string cvar = CVarName(equip.key);
        int32_t index = choices.IndexOf(CVarGetString(cvar.c_str(), ""));
        ModUI_PushID(equip.key);
        if (ModUI_Combo(DisplayName(equip).c_str(), &index, choices.values.data(), int32_t(choices.values.size()))) {
            CVarSetString(cvar.c_str(), choices.keys[index].c_str());
            CVarSave();
            looks.erase(std::string(equip.key));
        }
        ModUI_PopID();
    }
};
} // namespace pak
