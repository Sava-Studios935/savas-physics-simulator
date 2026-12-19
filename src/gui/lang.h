// Localisation: every user-visible string lives in assets/lang/lang.txt (embedded in the exe;
// a lang.txt next to the exe or in %APPDATA% overrides/extends it).
#pragma once
#include <string>
#include <vector>

namespace lang {

enum Id { EN = 0, SR, ES, FR, DE, ZH, COUNT };
struct Info { const char* code; const char* nativeName; };
const Info& info(int id);

void init();                    // load embedded + external file
void set(int id);               // switch language
int current();
bool has(const char* key);       // key exists (in the current language or English)
const char* T(const char* key); // translated text (falls back to English, then to the key itself)
// Positional parameters: "{0}", "{1}"... are replaced by args.
std::string Tf(const char* key, const std::vector<std::string>& args);
std::string subst(const std::string& fmt, const std::vector<std::string>& args);

}  // namespace lang
#define TR(k) (lang::T(k))
