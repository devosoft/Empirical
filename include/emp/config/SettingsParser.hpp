/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/config/SettingsParser.hpp
 * 
 * Recoverable, nonexecuting configuration syntax shared with SettingsManager.
 */

#pragma once

#ifndef INCLUDE_EMP_CONFIG_SETTINGS_PARSER_HPP_GUARD
#define INCLUDE_EMP_CONFIG_SETTINGS_PARSER_HPP_GUARD

#include <expected>
#include <functional>
#include <memory>

#include "../compiler/Lexer.hpp"

namespace emp {
  struct SettingsTokenIDs {
    int boolean, identifier, integer, real, string;
  };

  inline SettingsTokenIDs RegisterSettingsTokens(Lexer & lexer) {
    SettingsTokenIDs
      ids{lexer.AddToken("bool_val", "[Oo][Nn]|[Tt][Rr][Uu][Ee]|[Oo][Ff][Ff]|[Ff][Aa][Ll][Ss][Ee]"),
          lexer.AddToken("identifier", "[a-zA-Z_][a-zA-Z0-9_.]*"),
          lexer.AddToken("int", "[-+]?[0-9]+"),
          lexer.AddToken("double", "[-+]?([0-9]+(\\.[0-9]+)?|\\.[0-9]+)([eE][-+]?[0-9]+)?"),
          lexer.AddToken("string", "(\\\"([^\"\\\\]|(\\\\.))*\\\")|(\\'([^'\\\\]|(\\\\.))*\\')")};
    lexer.IgnoreToken("whitespace", "[ \\t\\r]+");
    lexer.IgnoreToken("comment", "#[^\\n]*");
    lexer.IgnoreToken("continue_line", "\\\\[ ]*\\n");
    return ids;
  }

  struct SettingsSourceLocation {
    size_t line = 1, column = 1;
  };

  struct SettingsParseDiagnostic {
    SettingsSourceLocation location;
    String message;
  };

  struct SettingsStatement {
    enum class Kind { Assignment, Directive, OpenScope, CloseScope };
    Kind kind = Kind::Assignment;
    String name;               ///< Fully scoped name for assignments and scopes.
    vector<String> arguments;  ///< Original lexemes, including literal delimiters.
    SettingsSourceLocation location;
    bool string_literal = false;
  };

  class SettingsParser {
    std::unique_ptr<Lexer> lexer = std::make_unique<Lexer>();
    SettingsTokenIDs ids         = RegisterSettingsTokens(*lexer);
  public:
    using Result = std::expected<vector<SettingsStatement>, vector<SettingsParseDiagnostic>>;

    /// Unknown directives are retained for caller validation. No setters or callbacks run.
    /// is_keyword disambiguates keyword arguments containing '=' or '{'.
    [[nodiscard]] Result Parse(const String & text,
                               const std::function<bool(const String &)> & is_keyword = {}) const {
      return Parse(*lexer, ids, text, is_keyword);
    }

    [[nodiscard]] static Result Parse(const Lexer & lexer,
                                      const SettingsTokenIDs & ids,
                                      const String & text,
                                      const std::function<bool(const String &)> & is_keyword = {}) {
      vector<SettingsStatement> statements;
      vector<String> scopes;
      vector<SettingsSourceLocation> scope_positions;
      vector<Token> tokens;
      vector<SettingsSourceLocation> positions;
      if (text.find('\0') != String::npos) {
        return std::unexpected(
          vector<SettingsParseDiagnostic>{{{1, 1}, "Configuration contains a NUL byte."}});
      }
      size_t line = 1, column = 1;
      for (const auto & token : lexer.Tokenize(text, "", true)) {
        if ((token == '\"' || token == '\'') ||
            (token == ids.string && !token.lexeme.IsLiteralString("\"'"))) {
          return std::unexpected(
            vector<SettingsParseDiagnostic>{{{line, column}, "Invalid quoted literal."}});
        }
        if (lexer.GetSaveToken(token.id)) {
          tokens.push_back(token);
          positions.push_back({line, column});
        }
        for (char c : token.lexeme) {
          if (c == '\n') {
            ++line;
            column = 1;
          } else {
            ++column;
          }
        }
      }
      size_t cursor = 0;
      auto qualify  = [&](const String & name) {
        String result;
        for (const auto & scope : scopes) { result += scope + "."; }
        return result + name;
      };
      auto failure = [](SettingsSourceLocation where, const String & message) -> Result {
        return std::unexpected(vector<SettingsParseDiagnostic>{{where, message}});
      };
      while (cursor < tokens.size()) {
        const auto first = tokens[cursor++];
        const auto where = positions[cursor - 1];
        if (first == ';' || first == '\n') { continue; }
        if (first == '}') {
          if (scopes.empty()) { return failure(where, "Unexpected closing scope."); }
          const auto name = qualify("");
          statements.push_back(
            {SettingsStatement::Kind::CloseScope, name.substr(0, name.size() - 1), {}, where});
          scopes.pop_back();
          scope_positions.pop_back();
          continue;
        }
        const bool keyword = scopes.empty() && is_keyword && is_keyword(first.lexeme);
        if (first != ids.identifier && !keyword && first != ids.boolean) {
          return failure(where, "Expected a setting, scope, or directive name.");
        }
        const String name = qualify(first.lexeme);
        if (!keyword && cursor < tokens.size() && tokens[cursor] == '{') {
          if (scopes.size() >= 128) {
            return failure(where, "Configuration scope nesting exceeds 128.");
          }
          ++cursor;
          statements.push_back({SettingsStatement::Kind::OpenScope, name, {}, where});
          scopes.push_back(first.lexeme);
          scope_positions.push_back(where);
        } else if (!keyword && cursor < tokens.size() && tokens[cursor] == '=') {
          ++cursor;
          if (cursor == tokens.size()) { return failure(where, "Missing setting value."); }
          const auto value = tokens[cursor++];
          if (!value.IsOneOf(ids.boolean, ids.identifier, ids.integer, ids.real, ids.string)) {
            return failure(where, "Expected a literal or named value after '='.");
          }
          statements.push_back(
            {SettingsStatement::Kind::Assignment, name, {value.lexeme}, where, value == ids.string});
        } else {
          vector<String> arguments;
          while (cursor < tokens.size() && tokens[cursor] != ';' && tokens[cursor] != '\n') {
            arguments.push_back(tokens[cursor++].lexeme);
          }
          statements.push_back(
            {SettingsStatement::Kind::Directive, name, std::move(arguments), where});
        }
      }
      if (!scopes.empty()) {
        return failure(scope_positions.back(), "Unclosed configuration scope.");
      }
      return statements;
    }
  };
}  // namespace emp
#endif
