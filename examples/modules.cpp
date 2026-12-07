// A small program using the standard library and libycxx extensions through named modules.
// Prints "libycxx example: ok" and returns 0 when every check holds.
import std.compat; // std, and the C library's names in the global namespace
import ycxx.extensions.cstring;
import ycxx.extensions.functional;

int main() {
  std::vector<std::string> words{"modules", "import", "std"};
  std::ranges::sort(words);
  auto joined = std::format("{}", words);
  std::map<std::string, std::size_t> lengths;
  for (const auto& w : words)
    lengths[w] = ::strlen(w.c_str());
  bool ok = joined == R"(["import", "modules", "std"])" && lengths.at("modules") == 7;
  ycxx::inplace_function<char()> fill_byte = [] { return '*'; };
  char filled[32]{};
  ycxx::memset_up_to<32>(filled, fill_byte(), lengths.at("modules") % sizeof filled);
  ok = ok && std::string_view(filled) == "*******";
  try {
    (void)words.at(9);
    ok = false;
  } catch (const std::out_of_range&) {
  }
  if (!ok)
    return 1;
  std::println("libycxx example: ok");
  return 0;
}
