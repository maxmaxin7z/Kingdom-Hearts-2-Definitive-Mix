#pragma once
#include <filesystem>
#include <string>
namespace kh2dm {
enum class CharacterMode : int { StandardSora=0, RoxasOnly=1 };
enum class FormLock : int { Normal=0, ValorOnly, WisdomOnly, LimitOnly, MasterOnly, FinalOnly, AntiOnly };
struct RunVariants {
 CharacterMode character=CharacterMode::StandardSora;
 FormLock form=FormLock::Normal;
 bool roxasMagicReplacement=false;
 float strengthMultiplier=1.0f;
 float defenseMultiplier=1.0f;
 bool driveGaugeFull=false;
 bool preventFormRevert=false;
 bool dualWield=false;
 bool antiSelectable=false;
 bool antiBuffed=false;
 float antiAttackMultiplier=1.0f;
 float antiDefenseMultiplier=1.0f;
 float antiDurationMultiplier=1.0f;
 bool antiAllowChestsItems=false;
 bool antiAllowReactionCommands=false;
 bool noCutscenes=false;
 bool unlockAllWorlds=false;
};
bool load_run_variants(const std::filesystem::path& ini, RunVariants& variants);
bool save_run_variants(const std::filesystem::path& ini, const RunVariants& variants);
bool apply_run_variants(class PineClient& pine, const RunVariants& variants, std::string& error);
bool apply_time_skipper(class PineClient& pine, const RunVariants& variants, std::string& error);
}
