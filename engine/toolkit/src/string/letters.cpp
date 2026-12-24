#include "string/letters.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iterator>

#include "string/letter_cases.hpp"

namespace paperboat::toolkit::string {
namespace {

// How many bytes the letter at the start of `text` (not empty) takes; 1 for a byte that is no UTF-8.
std::size_t letter_size(std::string_view text) {
  const auto byte = [&](std::size_t i) { return static_cast<unsigned char>(text[i]); };
  const unsigned char lead = byte(0);
  const std::size_t size = lead < 0x80 ? 1 : lead < 0xC2 ? 1 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : lead < 0xF5 ? 4 : 1;
  if (size == 1 || text.size() < size) return 1;
  for (std::size_t i = 1; i < size; ++i)
    if ((byte(i) & 0xC0) != 0x80) return 1;
  // written longer than it need be, half of a surrogate pair, or past the last code point
  if ((lead == 0xE0 && byte(1) < 0xA0) || (lead == 0xED && byte(1) > 0x9F) || (lead == 0xF0 && byte(1) < 0x90) ||
      (lead == 0xF4 && byte(1) > 0x8F))
    return 1;
  return size;
}

// A letter's code point; -1 for a byte that is no UTF-8.
std::int32_t code_of(std::string_view letter) {
  const auto byte = [&](std::size_t i) { return static_cast<std::int32_t>(static_cast<unsigned char>(letter[i])); };
  switch (letter.size()) {
    case 1: return byte(0) < 0x80 ? byte(0) : -1;
    case 2: return (byte(0) & 0x1F) << 6 | (byte(1) & 0x3F);
    case 3: return (byte(0) & 0x0F) << 12 | (byte(1) & 0x3F) << 6 | (byte(2) & 0x3F);
    default: return (byte(0) & 0x07) << 18 | (byte(1) & 0x3F) << 12 | (byte(2) & 0x3F) << 6 | (byte(3) & 0x3F);
  }
}

void append(std::string& out, std::int32_t code) {
  const auto put = [&](std::int32_t byte) { out += static_cast<char>(static_cast<unsigned char>(byte)); };
  if (code < 0x80) {
    put(code);
  } else if (code < 0x800) {
    put(0xC0 | code >> 6), put(0x80 | (code & 0x3F));
  } else if (code < 0x10000) {
    put(0xE0 | code >> 12), put(0x80 | (code >> 6 & 0x3F)), put(0x80 | (code & 0x3F));
  } else {
    put(0xF0 | code >> 18), put(0x80 | (code >> 12 & 0x3F)), put(0x80 | (code >> 6 & 0x3F)), put(0x80 | (code & 0x3F));
  }
}

template <std::size_t N>
std::int32_t paired(const CasePair (&pairs)[N], std::int32_t code) {
  const auto at = std::ranges::lower_bound(pairs, code, {}, &CasePair::from);
  return at != std::end(pairs) && at->from == code ? at->to : code;
}

std::int32_t upper_of(std::int32_t code) {
  const auto after = std::ranges::upper_bound(kCases, code, {}, &CaseRange::first);
  if (after != std::begin(kCases))
    if (const auto& r = *std::prev(after); code <= r.last && (code - r.first) % r.step == 0) return code + r.to_upper;
  return paired(kUpperOnly, code);
}

std::int32_t lower_of(std::int32_t code) {
  if (code >= 'A' && code <= 'Z') return code + 32;
  if (code < 0x80) return code;
  for (const auto& r : kCases)  // by their small letters: the capitals are in no order
    if (const auto small = code - r.to_upper; small >= r.first && small <= r.last && (small - r.first) % r.step == 0)
      return small;
  return paired(kLowerOnly, code);
}

bool apostrophe(std::int32_t code) { return code == '\'' || code == 0x2019; }

// A space or a sign between words: English's, and those of the blocks of Unicode that hold nothing else.
bool between_words(std::int32_t code) {
  if (code >= 0 && code < 0x80) return std::isspace(static_cast<int>(code)) || std::ispunct(static_cast<int>(code));
  if (code >= 0x80 && code < 0xC0) return code != 0xAA && code != 0xB5 && code != 0xBA;  // ª µ º are letters
  return code == 0xD7 || code == 0xF7 || (code >= 0x2000 && code < 0x2070) || (code >= 0x3000 && code < 0x3004);
}

// `text` with each letter as `change` makes it: from its code point, whether it is the first of a word, and whether it
// is the last.
template <class Change>
std::string changed(std::string_view text, Change change) {
  std::vector<std::int32_t> codes;
  const auto all = letters(text);
  for (const auto& letter : all) codes.push_back(code_of(letter));
  const auto in_word = [&](std::size_t i) { return i < codes.size() && !between_words(codes[i]); };
  std::string out;
  bool inside = false;  // a word
  for (std::size_t i = 0; i < codes.size(); ++i) {
    if (in_word(i)) {
      const std::int32_t code = codes[i];
      const bool goes_on = in_word(i + 1) || (i + 1 < codes.size() && apostrophe(codes[i + 1]) && in_word(i + 2));
      if (code < 0) out += all[i];
      else change(out, code, !inside, !goes_on);
      inside = true;
    } else {
      out += all[i];
      inside = inside && apostrophe(codes[i]) && in_word(i + 1);
    }
  }
  return out;
}

// Greek's s has a small letter of its own at the end of a word
void append_small(std::string& out, std::int32_t code, bool first, bool last) {
  append(out, code == 0x3A3 && last && !first ? 0x3C2 : lower_of(code));
}

}  // namespace

std::vector<std::string_view> letters(std::string_view text) {
  std::vector<std::string_view> out;
  for (std::size_t at = 0; at < text.size();) {
    const std::size_t size = letter_size(text.substr(at));
    out.push_back(text.substr(at, size));
    at += size;
  }
  return out;
}

std::string upper(std::string_view text) {
  return changed(text, [](std::string& out, std::int32_t code, bool, bool) {
    if (code == 0xDF) out += "SS";  // ß has no capital in use
    else append(out, upper_of(code));
  });
}

std::string lower(std::string_view text) { return changed(text, append_small); }

std::string title(std::string_view text) {
  return changed(text, [](std::string& out, std::int32_t code, bool first, bool last) {
    if (first) append(out, upper_of(code));
    else append_small(out, code, first, last);
  });
}

}  // namespace paperboat::toolkit::string
