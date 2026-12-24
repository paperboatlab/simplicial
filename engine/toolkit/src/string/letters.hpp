#pragma once

// The letters of a text, for the blocks that count, cut or change them. A text on a wire is UTF-8, where a letter
// outside English takes two to four bytes.

#include <string>
#include <string_view>
#include <vector>

namespace paperboat::toolkit::string {

// Each letter of `text`, in order, as its bytes in it (views into `text`, one after the other, nothing left out). A
// letter is a code point: an accent written as one of its own (e and U+0301, where é is usual) counts as one more. A
// byte that is no UTF-8 is a letter by itself.
std::vector<std::string_view> letters(std::string_view text);

// `text` in capitals (ß as SS), in small letters, or each word with a capital first and small letters after it. The
// same everywhere, whatever the computer's language. A word goes on over an apostrophe inside it: Pump's.
std::string upper(std::string_view text);
std::string lower(std::string_view text);
std::string title(std::string_view text);

}  // namespace paperboat::toolkit::string
