#pragma once

// A key as a person writes it in a block's `key` setting (Key, Key Hold, Switch), by the name the app sends it under:
// its KeyboardEvent.code.

#include <map>
#include <sstream>
#include <string>
#include <string_view>

namespace paperboat::toolkit {

// "KeyW" for w, W, "key w" and KeyW, "ArrowUp" for up and "arrow up": capitals, spaces, - and _ make no difference.
// A name it doesn't know stays as written.
inline std::string key_code(const std::string& written) {
  const auto small = [](std::string_view s) {
    std::string out;
    for (const char c : s)
      if (c != ' ' && c != '-' && c != '_') out += c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c;
    return out;
  };
  static const std::map<std::string, std::string> known = [&] {
    // each code, then the other names of its key
    std::istringstream keys(
        "Space spacebar | Enter return | Escape esc | Tab | Backspace | Delete del | Insert ins | Home | End | "
        "PageUp pgup | PageDown pgdn | ArrowUp up uparrow ↑ | ArrowDown down downarrow ↓ | ArrowLeft left leftarrow ← | "
        "ArrowRight right rightarrow → | ShiftLeft shift leftshift | ShiftRight rightshift | "
        "ControlLeft control leftcontrol ctrl leftctrl | ControlRight rightcontrol rightctrl | "
        "AltLeft alt leftalt option | AltRight rightalt altgr | MetaLeft meta cmd command | MetaRight | CapsLock | "
        "Comma , | Period . dot | Slash / | Semicolon ; | Quote ' | BracketLeft [ | BracketRight ] | Backslash \\ | "
        "Minus | Equal = | Backquote ` | NumpadEnter | NumpadAdd | NumpadSubtract | NumpadMultiply | NumpadDivide | "
        "NumpadDecimal");
    std::map<std::string, std::string> names;
    std::string code;
    for (std::string word; keys >> word;) {
      if (word == "|") {
        code.clear();
        continue;
      }
      if (code.empty()) code = word;
      names[small(word)] = code;
    }
    for (char c = 'a'; c <= 'z'; ++c)
      names[{c}] = names[std::string("key") + c] = std::string("Key") + static_cast<char>(c - ('a' - 'A'));
    for (char c = '0'; c <= '9'; ++c) {
      names[{c}] = names[std::string("digit") + c] = std::string("Digit") + c;
      names[std::string("num") + c] = names[std::string("numpad") + c] = std::string("Numpad") + c;
    }
    for (int n = 1; n <= 24; ++n) {
      const std::string f = std::to_string(n);  // nan-ok: an int
      names["f" + f] = "F" + f;
    }
    return names;
  }();
  const std::string name = small(written);
  if (name.empty() && !written.empty()) return written == "-" ? "Minus" : "Space";
  const auto it = known.find(name);
  return it == known.end() ? written : it->second;
}

}  // namespace paperboat::toolkit
