// The text blocks count, cut and change letters, not bytes: in whole runs, with letters outside English.

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "flow_run.hpp"
#include "../toolkit/src/string/letters.hpp"

using flow_run::json;
using flow_run::node;
using flow_run::wire;
namespace text = paperboat::toolkit::string;

namespace {

// What `block` makes of `given`, at its output `port`, as a Display shows it at the end of a run.
json made(const std::string& given, const std::string& block, json params, const std::string& port = "y") {
  const auto out = flow_run::run({node("given", "format", {{"template", given}}),
                                  node("block", block, std::move(params)), node("show", "display")},
                                 {wire("given.y", "block.text"), wire("block." + port, "show.in")});
  INFO(given << " into " << block << ": " << out.said("error"));
  CHECK(out.status == "done");
  return out.shown("show");
}

}  // namespace

TEST_CASE("Length counts letters, in every alphabet") {
  CHECK(made("Grüße", "length", json::object()) == 5);
  CHECK(made("paperboat", "length", json::object()) == 9);
  CHECK(made("Привет, мир", "length", json::object()) == 11);
  CHECK(made("日本語", "length", json::object()) == 3);
  CHECK(made("ok 🙂", "length", json::object()) == 4);
  CHECK(made("e\u0301", "length", json::object()) == 2);  // é written as e and an accent of its own: two code points
}

TEST_CASE("Substring cuts between letters") {
  CHECK(made("Grüße", "substring", {{"start", 0}, {"length", 3}}) == "Grü");
  CHECK(made("Grüße", "substring", {{"start", 3}, {"length", 1}}) == "ß");
  CHECK(made("Grüße", "substring", {{"start", -2}}) == "ße");
  CHECK(made("日本語", "substring", {{"start", 1}, {"length", 9}}) == "本語");
  CHECK(made("Grüße", "substring", {{"start", 9}, {"length", 2}}) == "");
}

TEST_CASE("Split with an empty delimiter gives the letters") {
  CHECK(made("Grüße", "split", {{"delimiter", ""}}) == "G\nr\nü\nß\ne");
  CHECK(made("Grüße", "split", {{"delimiter", ""}, {"index", 2}}) == "ü");
  CHECK(made("Grüße", "split", {{"delimiter", ""}}, "count") == 5);
  CHECK(made("rot, grün", "split", {{"delimiter", ", "}, {"index", 1}}) == "grün");
}

TEST_CASE("Change Case knows the letters outside English, and where a word begins") {
  const auto as = [](const char* mode, const std::string& given) {
    return made(given, "change_case", {{"mode", mode}}).get<std::string>();
  };
  CHECK(as("upper", "über Öl") == "ÜBER ÖL");
  CHECK(as("lower", "ÜBER ÖL") == "über öl");
  CHECK(as("title", "über öl") == "Über Öl");
  CHECK(as("upper", "Straße") == "STRASSE");
  CHECK(as("upper", "łódź, ñandú, çay") == "ŁÓDŹ, ÑANDÚ, ÇAY");
  CHECK(as("upper", "привет") == "ПРИВЕТ");
  CHECK(as("title", "МИР труд") == "Мир Труд");
  CHECK(as("lower", "ΟΔΟΣ ΣΟΦΙΑΣ, Σ") == "οδος σοφιας, σ");  // ς ends a word
  CHECK(as("upper", "日本語 🙂") == "日本語 🙂");
  // a word goes on over an apostrophe inside it, and only there
  CHECK(as("title", "pump's PUMP’S o'neil") == "Pump's Pump’s O'neil");
  CHECK(as("title", "'quoted' rock 'n' roll") == "'Quoted' Rock 'N' Roll");
  CHECK(as("title", "hello-world 3rd «öl»") == "Hello-World 3rd «Öl»");
}

TEST_CASE("every letter with another case goes there and back") {
  const auto utf8 = [](char32_t c) {
    std::string s;
    if (c < 0x80) return std::string(1, static_cast<char>(c));
    for (int shift = c < 0x800 ? 6 : c < 0x10000 ? 12 : 18, lead = 1; shift >= 0; shift -= 6, lead = 0)
      s += static_cast<char>((lead ? (c < 0x800 ? 0xC0 : c < 0x10000 ? 0xE0 : 0xF0) : 0x80) | ((c >> shift) & 0x3F));
    return s;
  };
  int pairs = 0;
  std::vector<std::string> lost;
  for (char32_t c = 0; c < 0x20000; ++c) {
    if (c >= 0xD800 && c < 0xE000) continue;
    const std::string letter = utf8(c);
    const std::string capital = text::upper(letter), small = text::lower(letter);
    if (text::letters(letter).size() != 1) lost.push_back(letter);
    if (capital != letter && text::lower(capital) == letter) ++pairs;
    // a capital's capital, and a small letter's small letter, is itself
    if (text::upper(capital) != capital || text::lower(small) != small) lost.push_back(letter);
  }
  CHECK(pairs == 1451);
  CHECK(lost == std::vector<std::string>{});
}

TEST_CASE("a byte that is no UTF-8 is a letter of its own, and stays as it is") {
  const std::string broken =
      "a\xC3z\xE2\x82\xED\xA0\x80";  // half of a letter, half of another, half of a surrogate pair
  const auto letters = text::letters(broken);
  CHECK(letters.size() == 8);
  std::string all;
  for (const auto& l : letters) all += l;
  CHECK(all == broken);
  CHECK(text::upper(broken) == "A\xC3Z\xE2\x82\xED\xA0\x80");
}
