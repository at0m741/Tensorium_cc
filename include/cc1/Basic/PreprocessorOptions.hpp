#pragma once

#include <string>
#include <string_view>

inline bool isMacroOption(std::string_view option) {
  return option.substr(0, 2) == "-D" || option.substr(0, 2) == "-U";
}

inline bool isMacroIdentifier(std::string_view name) {
  if (name.empty())
    return false;

  auto isLetter = [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
  };

  if (!isLetter(name.front()))
    return false;

  for (char c : name) {
    if (!isLetter(c) && !(c >= '0' && c <= '9'))
      return false;
  }

  return true;
}

inline bool parseMacroOption(int argc, char **argv, int &index,
                             std::string &option, std::string &error) {
  option = argv[index];

  if (option.size() == 2) {
    if (++index == argc || !argv[index][0]) {
      error = "expected a macro name idetifier " + option;
      return false;
    }

    option += argv[index];
  }

  std::string_view spec(option);
  spec.remove_prefix(2);

  auto equal = spec.find('=');
  auto name = spec.substr(0, equal);

  if (!isMacroIdentifier(name) ||
      (option[1] == 'U' && equal != std::string_view::npos) ||
      spec.find_first_of("\r\n") != std::string_view::npos ||
      spec.back() == '\\') {
    error = "invalid macro option '" + option + "'";
    return false;
  }

  return true;
}

inline std::string macroDirective(const std::string &option) {
  std::string spec = option.substr(2);

  if (option[1] == 'U')
    return "#undef " + spec + "\n";

  auto equal = spec.find('=');

  if (equal == std::string::npos)
    spec += " 1";
  else
    spec[equal] = ' ';

  return "#define " + spec + "\n";
}
