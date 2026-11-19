/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2023-2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 *
 * @file include/emp/tools/String.hpp
 * @brief Simple class to facilitate string manipulations
 * @note Status: ALPHA
 *
 * @todo Make constexpr
 * @todo Make handle non-'char' strings (i.e., use CharT template parameter)
 * @todo Make handle allocators
 * @todo Make work more broadly with string_views
 * @todo Maybe add special construct types like RESERVE, REPEAT, and TO_STRING for special builds?
 */

#pragma once

#ifndef INCLUDE_EMP_TOOLS_STRING_HPP_GUARD
#define INCLUDE_EMP_TOOLS_STRING_HPP_GUARD

#include <algorithm>         // std::count
#include <cerrno>            // errno, ERANGE
#include <expected>
#include <cmath>
#include <charconv>          // std::from_chars
#include <cctype>            // std::toupper and std::tolower
#include <concepts>          // std::same_as<>
#include <cstddef>           // size_t, nullptr_t
#include <cstdlib>           // std::abs
#include <format>            // std::format
#include <functional>        // std::function
#include <initializer_list>  // std::initializer_list
#include <limits>            // std::numeric_limits
#include <map>               // std::map
#include <ranges>            // std::ranges::range<T>
#include <sstream>           // std::stringstream
#include <string>            // std::string
#include <string_view>       // std::string_view
#include <type_traits>       // std::remove_cvref_t
#include <utility>           // std::move

#include "../base/assert.hpp"
#include "../base/concepts.hpp"
#include "../base/notify.hpp"
#include "../base/vector.hpp"
#include "../io/ANSI.hpp"
#include "../meta/meta.hpp"

#include "_StringSyntax.hpp"
#include "char_utils.hpp"  // emp::CharSet (+ functions)

namespace emp {

  class String;

  // Some stand-alone functions to generate String objects.
  template <typename... Ts>
  [[nodiscard]] inline String MakeString(Ts &&... args);

  [[nodiscard]] inline String MakeEscaped(char c, bool include_visible = true);
  [[nodiscard]] inline String MakeEscaped(const String & in, bool include_visible = true);
  [[nodiscard]] inline String MakeCSVSafe(const String & in);
  [[nodiscard]] inline String MakeWebSafe(const String & in, bool convert_space = false);
  [[nodiscard]] inline String MakeLiteral(char value);
  [[nodiscard]] inline String MakeLiteral(const std::string & value);
  template <typename T>
  [[nodiscard]] inline String MakeLiteral(const T & value);
  [[nodiscard]] inline char MakeCharFromLiteral(const String & value);
  [[nodiscard]] inline String MakeStringFromLiteral(const String & value, CharSet quotes = "\"");
  [[nodiscard]] inline int MakeIntFromLiteral(const String & value);
  template <typename T>
  [[nodiscard]] inline T MakeFromLiteral(const String & value);
  [[nodiscard]] inline String MakeUpper(const String & value);
  [[nodiscard]] inline String MakeLower(const String & value);
  [[nodiscard]] inline String MakeTitleCase(String value);
  [[nodiscard]] inline String PascalToCaps(String value);
  [[nodiscard]] inline String MakeCount(int val, const String & item, const String & plural_suffix);
  [[nodiscard]] inline String MakeCount(int val, const String & item);
  [[nodiscard]] inline String MakeHexString(std::unsigned_integral auto value, size_t min_width=1);
  [[nodiscard]] inline String MakeHexString(std::signed_integral auto value, size_t min_width=1);
  [[nodiscard]] inline String MakeRoman(int val);
  template <typename CONTAINER_T>
  [[nodiscard]] inline String MakeList(const CONTAINER_T & container, std::string separator = ",");
  template <typename... ARG_Ts>
  [[nodiscard]] inline String MakeArgList(ARG_Ts &&... args);
  template <typename CONTAINER_T, typename FUN_T>
  [[nodiscard]] inline String MakeEnglishList(const CONTAINER_T & container, FUN_T transform_fun);
  template <typename CONTAINER_T>
  [[nodiscard]] inline String MakeEnglishList(const CONTAINER_T & container);
  template <typename CONTAINER_T>
  [[nodiscard]] inline String MakeQuotedList(const CONTAINER_T & container);
  template <typename... Args>
  [[nodiscard]] inline String MakeFormatted(const std::format_string<Args...> & format,
                                            Args &&... args);
  [[nodiscard]] inline String MakeRepeat(const String & base, size_t n);

  [[nodiscard]] inline String MakeTrimFront(const String & in,
                                            const CharSet & chars = WhitespaceCharSet());
  [[nodiscard]] inline String MakeTrimBack(const String & in,
                                           const CharSet & chars = WhitespaceCharSet());
  [[nodiscard]] inline String MakeTrimmed(String in, const CharSet & chars = WhitespaceCharSet());
  [[nodiscard]] inline String MakeCompressed(String in,
                                             const CharSet & chars = WhitespaceCharSet(),
                                             char compress_to      = ' ',
                                             bool trim_start       = true,
                                             bool trim_end         = true);
  [[nodiscard]] inline String MakeFiltered(String in, const CharSet & chars);
  [[nodiscard]] inline String MakeRemoveChars(String in, const CharSet & chars);
  [[nodiscard]] inline String MakeSlugify(String in);

  template <typename CONTAINER_T>
  [[nodiscard]] inline String Join(const CONTAINER_T & container,
                                   const std::string & join_str = "",
                                   const std::string & open     = "",
                                   const std::string & close    = "");

  class String : public std::string {
  private:
    using Syntax = StringSyntax;

    static char & NoChar() {
      static thread_local char no_char;
      return no_char = '\0';  // Always reset NoChar() in case it was changed.
    }

    // Convert objects into a string of some kind.
    template <typename T>
    static auto Convert_(T && value) {
      using U = std::decay_t<T>;

      if constexpr (emp::hasToString<U>) {  // .ToString() member fun takes priority.
        return value.ToString();
      } else if constexpr (std::is_same_v<U, char>) {  // Avoid treating char as small int
        return emp::String(1, value);
      } else if constexpr (std::is_same_v<U, bool>) {
        return value ? "1" : "0";
      } else if constexpr (std::is_same_v<U, std::string_view>) {
        return std::string_view(value);
      } else if constexpr (std::convertible_to<U, std::string>) {  // If convertible, do so!
        return std::forward<T>(value);
      } else if constexpr (std::ranges::range<U>) {  // Break down containers with Join()
        return '{' + Join(value, ",") + '}';
      } else {  // If all else fails, send through std::format.
        return std::format("{}", value);
      }
    }

    // Quick check to ensure a position is legal.
    void AssertPos_([[maybe_unused]] size_t pos) const { emp_assert(pos < size(), pos, size()); }

    // Retrieve an iterator for a given position.
    [[nodiscard]] auto Iterator_(size_t pos) const {
      emp_assert(pos <= size(), pos, size());
      return begin() + static_cast<difference_type>(pos);
    }

  public:
    using std::string::allocator_type;
    using std::string::const_iterator;
    using std::string::const_pointer;
    using std::string::const_reference;
    using std::string::const_reverse_iterator;
    using std::string::difference_type;
    using std::string::iterator;
    using std::string::pointer;
    using std::string::reference;
    using std::string::reverse_iterator;
    using std::string::size_type;
    using std::string::value_type;

    // Constructors duplicating from std::string
    String() = default;

    String(const std::string & in_str) : std::string(in_str) {}

    String(std::string && in_str) : std::string(std::move(in_str)) {}

    String(const char * in_str) : std::string(in_str) {}

    String(size_t count, char in_str) : std::string(count, in_str) {}

    String(std::initializer_list<char> in_str) : std::string(in_str) {}

    String(const String & in_str, size_t start, size_t count = npos)
      : std::string(in_str, start, count) {}

    String(const std::string & in_str, size_t start, size_t count = npos)
      : std::string(in_str, start, count) {}

    String(const char * in_str, size_t count) : std::string(in_str, count) {}

    template <class InputIt>
    String(InputIt first, InputIt last) : std::string(first, last) {}

    String(std::string_view _in_view) : std::string(_in_view) {}

    String(std::nullptr_t) = delete;

    // ------ New constructors ------

    String(const String &) = default;
    String(String &&)      = default;

    // Allow a string to be transformed during construction, 1-to-1
    String(const std::string & in_str, const std::function<char(char)> & transform_fun) {
      reserve(in_str.size());  // Setup expected size.
      for (auto ch : in_str) { push_back(transform_fun(ch)); }
    }

    // Allow a string to be transformed during construction, 1-to-any
    String(const std::string & in_str, const std::function<String(char)> & transform_fun) {
      reserve(in_str.size());  // Setup expected size; assume size will be 1-to-1 by default.
      for (auto ch : in_str) { append(transform_fun(ch)); }
    }

    // ------ Destructor ------
    ~String() = default;

    // ------ Assignment operators ------

    String & operator=(const String &) = default;
    String & operator=(String &&)      = default;

    String & operator=(const std::string & _in) {
      std::string::operator=(_in);
      return *this;
    }

    String & operator=(std::string && _in) {
      std::string::operator=(std::move(_in));
      return *this;
    }

    String & operator=(const char * _in) {
      std::string::operator=(_in);
      return *this;
    }

    String & operator=(char _in) {
      std::string::operator=(_in);
      return *this;
    }

    String & operator=(std::string_view _in) {
      std::string::operator=(_in);
      return *this;
    }

    String & operator=(std::initializer_list<char> _in) {
      std::string::operator=(_in);
      return *this;
    }

    String & operator=(std::nullptr_t) = delete;

    template <typename... ARG_Ts>
    String & assign(ARG_Ts &&... args) {
      std::string::assign(std::forward<ARG_Ts>(args)...);
      return *this;
    }

    // ------ Static Values ------
    [[nodiscard]] static const String & StaticEmpty() {
      static const String empty = "";
      return empty;
    }

    // ------ Element Access ------
    // Inherited functions from std::string:
    //  char * data();
    //  const char * data() const;
    //  const char * c_str() const;
    [[nodiscard]] std::string & str() { return *this; }

    [[nodiscard]] const std::string & str() const { return *this; }

    [[nodiscard]] char & operator[](size_t pos) {
      AssertPos_(pos);
      return std::string::operator[](pos);
    }

    [[nodiscard]] char operator[](size_t pos) const {
      AssertPos_(pos);
      return std::string::operator[](pos);
    }

    [[nodiscard]] char & front() {
      AssertPos_(0);
      return std::string::front();
    }

    [[nodiscard]] char front() const {
      AssertPos_(0);
      return std::string::front();
    }

    [[nodiscard]] char & back() {
      AssertPos_(0);
      return std::string::back();
    }

    [[nodiscard]] char back() const {
      AssertPos_(0);
      return std::string::back();
    }

    [[nodiscard]] char & Get(size_t pos) { return (pos < size()) ? operator[](pos) : NoChar(); }

    [[nodiscard]] char Get(size_t pos) const { return (pos < size()) ? operator[](pos) : '\0'; }

    [[nodiscard]] String substr(size_t pos = 0, size_t count = npos) const {
      emp_assert(pos <= size(), pos, size());
      emp_assert(count == npos || count <= size() - pos, pos, count, size());
      return std::string::substr(pos, count);
    }

    [[nodiscard]] String GetRange(size_t start_pos, size_t end_pos) const {
      emp_assert(start_pos <= end_pos, start_pos, end_pos, size());
      emp_assert(end_pos <= size(), start_pos, end_pos, size());
      return std::string::substr(start_pos, end_pos - start_pos);
    }

    [[nodiscard]] std::string_view View(size_t start = 0, size_t out_size = npos) const {
      if (start == npos) { start = size(); }                // For failed find; return empty.
      emp_assert(start <= size(), start, size());
      if (out_size == npos) { out_size = size() - start; }  // npos size => View to end.
      emp_assert(out_size <= size() - start, start, out_size, size());
      return {data() + start, out_size};
    }

    [[nodiscard]] std::string_view ViewFront(size_t out_size) const { return View(0, out_size); }

    [[nodiscard]] std::string_view ViewBack(size_t out_size) const {
      emp_assert(out_size <= size());
      return View(size() - out_size, out_size);
    }

    [[nodiscard]] std::string_view ViewRange(size_t start, size_t end) const {
      emp_assert(start <= end, start, end, size());
      end = std::min(end, size());
      return View(start, end - start);
    }

    [[nodiscard]] std::string_view ViewTo(CharSet stop_chars,
                                          size_t start          = 0,
                                          const Syntax & syntax = Syntax::None()) const {
      const size_t end = Find(stop_chars, start, syntax);
      return ViewRange(start, end == npos ? size() : end);
    }

    [[nodiscard]] std::string_view ViewBackTo(CharSet stop_chars,
                                              size_t start          = npos,
                                              const Syntax & syntax = Syntax::None()) const {
      return View(RFind(stop_chars, start, syntax));
    }

    [[nodiscard]] std::string_view ViewWord(const Syntax & syntax = Syntax::Quotes(),
                                            size_t start          = 0) const {
      return ViewTo(" \n\t\r", start, syntax);
    }

    [[nodiscard]] std::string_view ViewLine(const Syntax & syntax = Syntax::Quotes(),
                                            size_t start          = 0) const {
      return ViewTo("\n", start, syntax);
    }

    // ------ Iterators ------
    // Inherited functions from std::string:
    //  iterator begin();
    //  const_iterator begin() const;
    //  const_iterator cbegin() const;
    //  reverse_iterator rbegin();
    //  const_reverse_iterator rbegin() const;
    //  const_reverse_iterator crbegin() const;
    //  iterator end();
    //  const_iterator end() const;
    //  const_iterator cend() const;
    //  reverse_iterator rend();
    //  const_reverse_iterator rend() const;
    //  const_reverse_iterator crend() const;


    // ------ Capacity ------
    // Inherited functions from std::string:
    //  bool empty() const;
    //  size_t size() const;
    //  size_t length() const;
    //  size_t max_size() const;
    //  size_t capacity() const;
    //  void reserve(size_t new_cap);
    //  void shrink_to_fit();
    [[nodiscard]] int ssize() const {
      emp_assert(size() <= static_cast<size_t>(std::numeric_limits<int>::max()), size());
      return static_cast<int>(size());
    }

    // ------ Classification and Comparisons ------
    // Inherited functions from std::string:
    //  int compare(...);
    //  bool starts_with(...) const noexcept;
    //  bool ends_with(...) const noexcept;
    //  bool contains(...) const noexcept;

    [[nodiscard]] bool HasAt(const String & test, size_t pos) const {
      return pos <= size() && test.size() <= size() - pos && View(pos, test.size()) == test;
    }

    [[nodiscard]] bool HasPrefix(const String & prefix) const { return starts_with(prefix); }

    [[nodiscard]] bool HasSuffix(const String & suffix) const { return ends_with(suffix); }

    [[nodiscard]] size_t Hash() const noexcept { return std::hash<std::string>{}(*this); }

    // ------ Simple Analysis ------

    // Count the number of occurrences of a specific character.
    [[nodiscard]] size_t Count(char c, size_t start = 0) const {
      return static_cast<size_t>(std::count(Iterator_(start), end(), c));
    }

    // Count the number of occurrences of a specific character within a range.
    [[nodiscard]] size_t Count(char c, size_t start, size_t end) const {
      emp_assert(start <= end, start, end, size());
      return static_cast<size_t>(std::count(Iterator_(start), Iterator_(end), c));
    }

    /// Test if an string is formatted as a literal character.
    [[nodiscard]] inline bool IsLiteralChar() const;

    /// Test if an string is formatted as a literal string.
    [[nodiscard]] inline bool IsLiteralString(CharSet quote_marks = "\"") const;

    /// Explain what string is NOT formatted as a literal string.
    [[nodiscard]] inline String DiagnoseLiteralString(CharSet quote_marks = "\"") const;

    /// Is string composed only of a set of characters (can be provided as a string)
    [[nodiscard]] bool IsComposedOf(CharSet char_set) const { return char_set.Has(*this); }

    /// Is this string one of the strings provided?
    template <typename... ARG_Ts>
    [[nodiscard]] bool IsOneOf(ARG_Ts &&... args) const
      requires(std::equality_comparable_with<emp::String, ARG_Ts> && ...)
    {
      return ((*this == std::forward<ARG_Ts>(args)) || ...);
    }

    /// Is string a valid number (int, floating point, or scientific notation all valid)
    [[nodiscard]] inline bool IsNumber(bool allow_float=true) const;

    /// Is string a valid identifier? At least one char; cannot begin with digit, only letters, digits and `_`
    [[nodiscard]] bool IsIdentifier() const {
      return !empty() && !HasDigitAt(0) && IDCharSet().Has(*this);
    }

    /// Is string a valid chain of identifiers like base.next.val123
    [[nodiscard]] bool IsIdentifierChain(char chain_char='.') const {
      bool at_start = true;
      for (char cur : *this) {
        if (at_start && (is_digit(cur) || cur == chain_char)) return false;
        if (!is_idchar(cur) && cur != chain_char) return false;
        at_start = (cur == chain_char);
      }
      return !at_start;
    }

    [[nodiscard]] bool OnlyLower() const { return LowerCharSet().Has(*this); }

    [[nodiscard]] bool OnlyUpper() const { return UpperCharSet().Has(*this); }

    [[nodiscard]] bool OnlyDigits() const { return DigitCharSet().Has(*this); }

    [[nodiscard]] bool OnlyAlphanumeric() const { return AlphanumericCharSet().Has(*this); }

    [[nodiscard]] bool OnlyWhitespace() const { return WhitespaceCharSet().Has(*this); }

    [[nodiscard]] bool OnlyIDChars() const { return IDCharSet().Has(*this); }

    [[nodiscard]] bool HasOneOf(CharSet char_set) const { return char_set.HasAny(*this); }

    [[nodiscard]] bool Has(char c) const { return Find(c) != npos; }

    [[nodiscard]] bool HasWhitespace() const { return WhitespaceCharSet().HasAny(*this); }

    [[nodiscard]] bool HasNonwhitespace() const { return !WhitespaceCharSet().Has(*this); }

    [[nodiscard]] bool HasUpper() const { return UpperCharSet().HasAny(*this); }

    [[nodiscard]] bool HasLower() const { return LowerCharSet().HasAny(*this); }

    [[nodiscard]] bool HasLetter() const { return LetterCharSet().HasAny(*this); }

    [[nodiscard]] bool HasDigit() const { return DigitCharSet().HasAny(*this); }

    [[nodiscard]] bool HasAlphanumeric() const { return AlphanumericCharSet().HasAny(*this); }

    [[nodiscard]] bool HasCharAt(char c, size_t pos) const {
      return (pos < size()) && (Get(pos) == c);
    }

    [[nodiscard]] bool HasOneOfAt(CharSet opts, size_t pos) const { return opts.HasAt(*this, pos); }

    [[nodiscard]] bool HasDigitAt(size_t pos) const { return DigitCharSet().HasAt(*this, pos); }

    [[nodiscard]] bool HasLetterAt(size_t pos) const { return LetterCharSet().HasAt(*this, pos); }

    [[nodiscard]] bool HasUpperAt(size_t pos) const { return UpperCharSet().HasAt(*this, pos); }

    [[nodiscard]] bool HasLowerAt(size_t pos) const { return LowerCharSet().HasAt(*this, pos); }

    [[nodiscard]] bool HasWhitespaceAt(size_t pos) const {
      return WhitespaceCharSet().HasAt(*this, pos);
    }

    [[nodiscard]] size_t CountWhitespace() const { return WhitespaceCharSet().CountMatches(*this); }

    [[nodiscard]] size_t CountNonwhitespace() const { return size() - CountWhitespace(); }

    [[nodiscard]] size_t CountUpper() const { return UpperCharSet().CountMatches(*this); }

    [[nodiscard]] size_t CountLower() const { return LowerCharSet().CountMatches(*this); }

    [[nodiscard]] size_t CountLetters() const { return LetterCharSet().CountMatches(*this); }

    [[nodiscard]] size_t CountDigits() const { return DigitCharSet().CountMatches(*this); }

    [[nodiscard]] size_t CountAlphanumeric() const {
      return AlphanumericCharSet().CountMatches(*this);
    }

    [[nodiscard]] size_t CountFrontWhitespace() const {
      return WhitespaceCharSet().CountFrontMatches(*this);
    }

    [[nodiscard]] size_t CountFrontUpper() const { return UpperCharSet().CountFrontMatches(*this); }

    [[nodiscard]] size_t CountFrontLower() const { return LowerCharSet().CountFrontMatches(*this); }

    [[nodiscard]] size_t CountFrontLetters() const {
      return LetterCharSet().CountFrontMatches(*this);
    }

    [[nodiscard]] size_t CountFrontDigits() const {
      return DigitCharSet().CountFrontMatches(*this);
    }

    [[nodiscard]] size_t CountFrontAlphanumeric() const {
      return AlphanumericCharSet().CountFrontMatches(*this);
    }

    // ------ Removals and Extractions ------
    // Inherited functions from std::string:
    //  void pop_back();

    String & clear() noexcept {
      std::string::clear();
      return *this;
    }

    String & erase(size_t index = 0, size_t count = npos) {
      std::string::erase(index, count);
      return *this;
    }

    iterator erase(const_iterator pos) { return std::string::erase(pos); }

    iterator erase(const_iterator first, const_iterator last) {
      return std::string::erase(first, last);
    }

    String & RemoveWhitespace() { return RemoveChars(WhitespaceCharSet()); }

    String & RemoveUpper() { return RemoveChars(UpperCharSet()); }

    String & RemoveLower() { return RemoveChars(LowerCharSet()); }

    String & RemoveLetters() { return RemoveChars(LetterCharSet()); }

    String & RemoveDigits() { return RemoveChars(DigitCharSet()); }

    String & RemovePunctuation() { return RemoveChars(PunctuationCharSet()); }

    [[nodiscard]] String AsRemoveWhitespace() const { return MakeRemoveChars(*this, WhitespaceCharSet()); }

    [[nodiscard]] String AsRemoveUpper() const { return MakeRemoveChars(*this, UpperCharSet()); }

    [[nodiscard]] String AsRemoveLower() const { return MakeRemoveChars(*this, LowerCharSet()); }

    [[nodiscard]] String AsRemoveLetters() const { return MakeRemoveChars(*this, LetterCharSet()); }

    [[nodiscard]] String AsRemoveDigits() const { return MakeRemoveChars(*this, DigitCharSet()); }

    [[nodiscard]] String AsRemovePunctuation() const { return MakeRemoveChars(*this, PunctuationCharSet()); }

    String & Resize(size_t new_size) {
      resize(new_size);
      return *this;
    }

    String & ResizeTo(CharSet chars, const Syntax & syntax = Syntax::None()) {
      return Resize(std::min(Find(chars, 0, syntax), size()));
    }

    String & ResizeTo(const String & delim, const Syntax & syntax = Syntax::None()) {
      return Resize(std::min(Find(delim, 0, syntax), size()));
    }

    inline bool PopIf(char c);
    inline bool PopIf(const String & in);
    inline bool PopIfAny(CharSet chars);
    inline String PopAll();
    inline String PopFixed(size_t end_pos, size_t delim_size = 0);
    inline String Pop(CharSet chars = " \n\t\r", const Syntax & syntax = Syntax::None());
    inline String PopTo(const String & delim, const Syntax & syntax = Syntax::None());

    String PopWord(const Syntax & syntax = Syntax::None()) { return Pop(" \n\t\r", syntax); }

    String PopLine(const Syntax & syntax = Syntax::None()) { return Pop("\n", syntax); }

    inline String PopQuote(const Syntax & syntax = Syntax::Quotes());
    inline String PopParen(const Syntax & syntax = Syntax::Parens());
    inline String PopLiteralSigned();

    long long PopSigned() {
      const String literal = PopLiteralSigned();
      return std::strtoll(literal.c_str(), nullptr, 10);
    }

    inline String PopLiteralUnsigned();

    unsigned long long PopUnsigned() {
      const String literal = PopLiteralUnsigned();
      return std::strtoull(literal.c_str(), nullptr, 10);
    }

    inline String PopLiteralFloat();

    double PopFloat() {
      const String literal = PopLiteralFloat();
      return std::strtod(literal.c_str(), nullptr);
    }

    String PopLiteralChar(const Syntax & syntax = Syntax::CharQuotes()) { return PopQuote(syntax); }

    char PopChar() {
      return empty() ? '\0' : PopFixed(1)[0];
    }

    template <typename T>
    inline String PopLiteral(const Syntax & syntax = Syntax::Quotes());
    template <typename T>
    inline T PopFromLiteral(const Syntax & syntax = Syntax::Quotes());

    // ------ Insertions and Additions ------
    // Inherited functions from std::string:
    //  void push_back(char c);

    String & insert(size_t index, const String & in) {
      std::string::insert(index, in);
      return *this;
    }

    String & insert(size_t index, const String & in, size_t pos, size_t count = npos) {
      std::string::insert(index, in, pos, count);
      return *this;
    }

    template <typename... ARG_Ts>
    String & insert(size_t index, ARG_Ts &&... args) {
      std::string::insert(index, std::forward<ARG_Ts>(args)...);
      return *this;
    }

    template <typename... ARG_Ts>
    auto insert(const_iterator pos, ARG_Ts &&... args) {
      return std::string::insert(pos, std::forward<ARG_Ts>(args)...);
    }

    String & append(const String & in) {
      std::string::append(in);
      return *this;
    }

    String & append(const String & in, size_t pos, size_t count) {
      std::string::append(in, pos, count);
      return *this;
    }

    template <typename... ARG_Ts>
    String & append(ARG_Ts &&... args) {
      std::string::append(std::forward<ARG_Ts>(args)...);
      return *this;
    }

    template <typename ARG_T>
    String & operator+=(ARG_T && arg) {
      std::string::operator+=(std::forward<ARG_T>(arg));
      return *this;
    }

    template <typename... ARG_Ts>
    String & Prepend(ARG_Ts &&... args) {
      return insert(0, Make(std::forward<ARG_Ts>(args)...));
    }

    String & PadFront(char padding, size_t target_size) {
      if (size() < target_size) { std::string::insert(0, target_size - size(), padding); }
      return *this;
    }

    String & PadBack(char padding, size_t target_size) {
      if (size() < target_size) { *this += std::string(target_size - size(), padding); }
      return *this;
    }

    // ------ Direct Modifications ------
    // Inherited functions from std::string:
    //  size_t copy(char * dest, size_t count, size_t pos=0) const
    //  void swap(String & other)

    // Usage: replace(position, length, "new sub_string");
    template <typename... ARG_Ts>
    String & replace(ARG_Ts &&... args) {
      std::string::replace(std::forward<ARG_Ts>(args)...);
      return *this;
    }

    String & resize(size_t count, char c = '\0') {
      std::string::resize(count, c);
      return *this;
    }

    // Replace all instance of one character with another, from starting point.
    // Return number of changes made.
    inline size_t ReplaceAll(char from, char to, size_t start = 0);

    // Replace all instance of one string with another, from starting point.
    // Return number of changes made.
    inline size_t ReplaceAll(const String & from, const String & to, size_t start = 0);

    // Replace all members from one character set with a specific char, from starting point.
    // Return number of changes made.
    inline String & ReplaceSet(CharSet from, char to, size_t start = 0);

    String & ReplaceRange(size_t start, size_t end, const String & value) {
      emp_assert(start <= end, start, end, size());
      emp_assert(end <= size(), start, end, size());
      return replace(start, end - start, value);
    }

    // Find any instances of ${X} and replace with dictionary lookup of X in new variable.
    template <typename MAP_T>
    [[nodiscard]] String AsReplaceVars(const MAP_T & var_map,
                                       const String & symbol = "$",
                                       const Syntax & syntax = Syntax::Full()) const;

    // Find any instances of ${X} and replace with dictionary lookup of X in this variable.
    template <typename MAP_T>
    String & SetReplaceVars(const MAP_T & var_map,
                            const String & symbol = "$",
                            const Syntax & syntax = Syntax::Full());

    // Find any instance of MACRO_NAME(ARGS) and call replace it with return from fun(ARGS).
    template <typename FUN_T>
    String & ReplaceMacro(const String & start_str,
                          const String & end_str,
                          const FUN_T & fun,
                          const Syntax & syntax = Syntax{"\"", "()"});


    // ------ Searching ------
    // Inherited functions from std::string:
    // size_t find(...) const
    // size_t rfind(...) const
    // size_t find_first_of(...) const
    // size_t find_first_not_of(...) const
    // size_t find_last_of(...) const
    // size_t find_last_not_of(...) const

    [[nodiscard]] inline size_t FindQuoteMatch(size_t pos = 0) const;
    [[nodiscard]] inline size_t FindParenMatch(size_t pos            = 0,
                                               const Syntax & syntax = Syntax::Parens()) const;
    [[nodiscard]] inline size_t RFindQuoteMatch(size_t pos = npos) const;
    [[nodiscard]] inline size_t RFindParenMatch(size_t pos            = npos,
                                                const Syntax & syntax = Syntax::RParens()) const;
    [[nodiscard]] inline size_t FindMatch(size_t pos            = 0,
                                          const Syntax & syntax = Syntax::Full()) const;
    [[nodiscard]] inline size_t RFindMatch(size_t pos            = npos,
                                           const Syntax & syntax = Syntax::Full()) const;
    [[nodiscard]] inline size_t Find(char target,
                                     size_t start          = 0,
                                     const Syntax & syntax = Syntax::None()) const;
    [[nodiscard]] inline size_t Find(const String & target,
                                     size_t start          = 0,
                                     const Syntax & syntax = Syntax::None()) const;
    [[nodiscard]] inline size_t Find(const CharSet & char_set,
                                     size_t start          = 0,
                                     const Syntax & syntax = Syntax::None()) const;

    [[nodiscard]] size_t Find(const char * target,
                              size_t start          = 0,
                              const Syntax & syntax = Syntax::None()) const {
      return Find(String(target), start, syntax);
    }

    [[nodiscard]] inline size_t RFind(char target,
                                      size_t start          = npos,
                                      const Syntax & syntax = Syntax::None()) const;
    [[nodiscard]] inline size_t RFind(const String & target,
                                      size_t start          = npos,
                                      const Syntax & syntax = Syntax::None()) const;
    [[nodiscard]] inline size_t RFind(const CharSet & char_set,
                                      size_t start          = npos,
                                      const Syntax & syntax = Syntax::None()) const;

    [[nodiscard]] size_t RFind(const char * target,
                               size_t start          = npos,
                               const Syntax & syntax = Syntax::None()) const {
      return RFind(String(target), start, syntax);
    }

    inline void FindAll(char target,
                        emp::vector<size_t> & results,
                        const Syntax & syntax = Syntax::None()) const;
    [[nodiscard]] inline emp::vector<size_t> FindAll(char target,
                                                     const Syntax & syntax = Syntax::None()) const;
    template <typename... Ts>
    [[nodiscard]] inline size_t FindAnyOfFrom(size_t start,
                                              const String & test1,
                                              Ts... tests) const;
    template <typename T, typename... Ts>
    [[nodiscard]] inline size_t FindAnyOf(T test1, Ts... tests) const;
    [[nodiscard]] inline size_t FindID(const String & target,
                                       size_t start,
                                       const Syntax & syntax = Syntax::Quotes()) const;

    [[nodiscard]] size_t FindWhitespace(size_t start          = 0,
                                        const Syntax & syntax = Syntax::None()) const {
      return Find(WhitespaceCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindNonWhitespace(size_t start          = 0,
                                           const Syntax & syntax = Syntax::None()) const {
      return Find(!WhitespaceCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindUpper(size_t start = 0, const Syntax & syntax = Syntax::None()) const {
      return Find(UpperCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindNonUpper(size_t start          = 0,
                                      const Syntax & syntax = Syntax::None()) const {
      return Find(!UpperCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindLower(size_t start = 0, const Syntax & syntax = Syntax::None()) const {
      return Find(LowerCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindNonLower(size_t start          = 0,
                                      const Syntax & syntax = Syntax::None()) const {
      return Find(!LowerCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindLetter(size_t start          = 0,
                                    const Syntax & syntax = Syntax::None()) const {
      return Find(LetterCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindNonLetter(size_t start          = 0,
                                       const Syntax & syntax = Syntax::None()) const {
      return Find(!LetterCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindDigit(size_t start = 0, const Syntax & syntax = Syntax::None()) const {
      return Find(DigitCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindNonDigit(size_t start          = 0,
                                      const Syntax & syntax = Syntax::None()) const {
      return Find(!DigitCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindAlphanumeric(size_t start          = 0,
                                          const Syntax & syntax = Syntax::None()) const {
      return Find(AlphanumericCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindNonAlphanumeric(size_t start          = 0,
                                             const Syntax & syntax = Syntax::None()) const {
      return Find(!AlphanumericCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindIDChar(size_t start          = 0,
                                    const Syntax & syntax = Syntax::None()) const {
      return Find(IDCharSet(), start, syntax);
    }

    [[nodiscard]] size_t FindNonIDChar(size_t start          = 0,
                                       const Syntax & syntax = Syntax::None()) const {
      return Find(!IDCharSet(), start, syntax);
    }

    // ------ Other Views ------
    [[nodiscard]] std::string_view ViewNestedBlock(size_t start          = 0,
                                                   const Syntax & syntax = Syntax::Full()) const {
      const size_t match = FindParenMatch(start, syntax);
      emp_assert(match != npos, start, *this);
      return match == npos ? std::string_view{} : ViewRange(start + 1, match);
    }

    [[nodiscard]] std::string_view ViewQuote(size_t start          = 0,
                                             const Syntax & syntax = Syntax::Quotes()) const {
      if (!syntax.IsQuote(Get(start))) { return {}; }
      const size_t match = FindQuoteMatch(start);
      return match == npos ? std::string_view{} : ViewRange(start, match + 1);
    }

    // Return string_view starting at a specified position, and advance that position
    // Helper function for scanning.
    std::string_view ScanTo(size_t & pos, size_t stop_pos) const {
      const size_t start = pos;
      return ViewRange(start, pos = std::min(stop_pos, size()));
    }

    std::string_view ScanWhile(size_t & pos, CharSet chars) const {
      const size_t start = pos;
      while (pos < size() && chars.Has(Get(pos))) { ++pos; }
      return ViewRange(start, pos);
    }

    // std::string_view ScanView(std::function<std::string_view(size_t pos)> fun, size_t & pos) const {
    //   auto out = fun(pos);
    //   pos += out.size();
    //   return out;
    // }

    char ScanChar(size_t & pos) const {
      emp_assert(pos < size(), pos, size());
      return Get(pos++);
    }

    std::string_view ScanWhitespace(size_t & pos) const {
      return ScanWhile(pos, WhitespaceCharSet());
    }

    std::string_view ScanUpper(size_t & pos) const { return ScanWhile(pos, UpperCharSet()); }

    std::string_view ScanLower(size_t & pos) const { return ScanWhile(pos, LowerCharSet()); }

    std::string_view ScanLetters(size_t & pos) const { return ScanWhile(pos, LetterCharSet()); }

    std::string_view ScanDigits(size_t & pos) const { return ScanWhile(pos, DigitCharSet()); }

    std::string_view ScanAlphanumeric(size_t & pos) const {
      return ScanWhile(pos, AlphanumericCharSet());
    }

    std::string_view ScanNestedBlock(size_t & pos) const {
      const size_t start = pos;
      const size_t match = FindParenMatch(start, Syntax::Full());
      if (match == npos) { return {}; }
      pos = match + 1;
      return ViewRange(start + 1, match);
    }

    std::string_view ScanQuote(size_t & pos) const {
      auto out = ViewQuote(pos);
      pos += out.size();
      return out;
    }

    // ScanWord is a non-destructive PopWord; it will return a view of the next contiguous block
    // of non-whitespace but move pos to after the whitespace char.
    std::string_view ScanWord(size_t & pos) const {
      const std::string_view out = ScanTo(pos, FindWhitespace(pos));
      if (pos < size()) { ++pos; }
      return out;
    }

    // Additional scanning that also converts type.
    char ScanAsChar(size_t & pos) const { return ScanChar(pos); }

    inline int ScanAsInt(size_t & pos) const;

    // ------ Transformations into non-Strings ------
    // Note: For efficiency there are two versions of most of these: one where the output
    // data structure is provided and one where it must be generated.

    template <typename T>
    [[deprecated("Use As<T>() instead.")]]
    T ConvertTo() const {
      return As<T>();
    }

    template <typename DELIM_T = emp::String>
    inline void Slice(emp::vector<String> & out_set,
                      const DELIM_T & delim = ",",
                      const Syntax & syntax = Syntax::Quotes(),
                      bool trim_whitespace  = false) const;

    template <typename DELIM_T = emp::String>
    [[nodiscard]] inline emp::vector<String> Slice(const DELIM_T & delim = ",",
                                                   const Syntax & syntax = Syntax::Quotes(),
                                                   bool trim_whitespace  = false) const;

    inline void ViewSlices(emp::vector<std::string_view> & out_set,
                           const String & delim  = ",",
                           const Syntax & syntax = Syntax::Quotes()) const;

    [[nodiscard]] inline emp::vector<std::string_view>
    ViewSlices(const String & delim = ",", const Syntax & syntax = Syntax::Quotes()) const;

    inline void SliceAssign(std::map<String, String> & result_map,
                            const String & delim     = ",",
                            const String & assign_op = "=",
                            const Syntax & syntax    = Syntax::Quotes(),
                            bool trim_whitespace     = true) const;

    [[nodiscard]] inline std::map<String, String> SliceAssign(
      const String & delim     = ",",
      const String & assign_op = "=",
      const Syntax & syntax    = Syntax::Quotes(),
      bool trim_whitespace     = true) const;

    // ------ Other Operators ------
    // Inherited functions from std::string:
    //  bool operator==(const String & in) const
    //  bool operator!=(const String & in) const
    //  bool operator<(const String & in) const
    //  bool operator<=(const String & in) const
    //  bool operator>(const String & in) const
    //  bool operator>=(const String & in) const
    //  bool operator<=>(const String & in) const
    //  std::string operator+(const std::string & in) const

    template <typename T>
    [[nodiscard]] String operator+(T && in) const {
      using U = std::remove_cvref_t<T>;
      if constexpr (std::same_as<U, std::string_view>) {
        String out = *this;
        out.append(in);
        return out;
      } else if constexpr (std::derived_from<U, std::string>) {
        return str() + std::forward<T>(in);
      } else {
        return str() + Make(in);
      }
    }

    [[nodiscard]] String operator*(size_t count) const {
      String out;
      emp_assert(empty() || count <= out.max_size() / size(), size(), count);
      out.reserve(size() * count);
      for (size_t i = 0; i < count; ++i) { out += *this; }
      return out;
    }

    //  ------ FORMATTING ------
    // Set* replaces the current string with argument OR converts the current string if no argument.
    // As* Returns a modified version of the current string, leaving original intact.
    // Append* adds to the end of the current string.
    // Most also have stand-alone Make* versions where the core implementation is found.

    template <typename... Ts>
    String & Set(Ts &&... args) {
      return *this = Make(std::forward<Ts>(args)...);
    }

    struct NumericParseOptions {
      bool allow_whitespace = true;
      bool finite_only = false;
    };

    /// Recoverable arithmetic conversion. All non-whitespace input must be consumed.
    /// Error strings distinguish invalid input, range errors, and nonfinite results.
    template <typename T>
      requires (std::is_arithmetic_v<T> && !std::same_as<T, bool>)
    [[nodiscard]] std::expected<T, std::string> TryAs(
      NumericParseOptions options = {true, false}) const {
      const char * begin = data();
      const char * end = begin + size();
      if (options.allow_whitespace) {
        while (begin != end && std::isspace(static_cast<unsigned char>(*begin))) ++begin;
        while (begin != end && std::isspace(static_cast<unsigned char>(end[-1]))) --end;
      } else if (begin != end && (std::isspace(static_cast<unsigned char>(*begin))
                              || std::isspace(static_cast<unsigned char>(end[-1])))) {
        return std::unexpected("Surrounding whitespace is not allowed.");
      }
      if (begin == end) return std::unexpected("Expected a number.");
      T value{};
      if constexpr (std::integral<T>) {
        if (*begin == '+') {
          ++begin;
          if (begin == end || *begin == '+' || *begin == '-')
            return std::unexpected("Invalid integer syntax.");
        }
        const auto [ptr, error] = std::from_chars(begin, end, value);
        if (error == std::errc::result_out_of_range)
          return std::unexpected("Number is outside the destination type's range.");
        if (error != std::errc{} || ptr != end)
          return std::unexpected("Invalid integer syntax or trailing characters.");
      } else {
        // A bounded copy also makes embedded NULs and trailing bytes rejectable.
        const std::string input(begin, end);
        char * parsed_end = nullptr;
        errno = 0;
        if constexpr (std::same_as<T, float>) value = std::strtof(input.c_str(), &parsed_end);
        else if constexpr (std::same_as<T, double>) value = std::strtod(input.c_str(), &parsed_end);
        else value = std::strtold(input.c_str(), &parsed_end);
        if (errno == ERANGE)
          return std::unexpected("Number is outside the destination type's range.");
        if (parsed_end == input.c_str() || parsed_end != input.c_str() + input.size())
          return std::unexpected("Invalid floating-point syntax or trailing characters.");
        if (options.finite_only && !std::isfinite(value))
          return std::unexpected("Expected a finite number.");
      }
      return value;
    }

    /// Convert arithmetic values, returning fallback_val on failure.
    template <typename T>
    [[nodiscard]] T As(const T & fallback_val=T{}) const {
      using value_t = std::remove_cv_t<T>;
      if constexpr (std::same_as<value_t, std::string> || std::same_as<value_t, emp::String>) {
        return *this;
      } else if constexpr (std::floating_point<value_t> || (std::integral<value_t>
        && !std::same_as<value_t, bool> && !std::same_as<value_t, char>
        && !std::same_as<value_t, signed char> && !std::same_as<value_t, unsigned char>)) {
        return TryAs<value_t>().value_or(fallback_val);
      } else {
        std::stringstream ss;
        ss << *this;
        value_t out{};
        ss >> out;
        return ss.fail() ? fallback_val : out;
      }
    }

    template <typename... Ts>
    String & Append(Ts &&... args) {
      return *this += Make(std::forward<Ts>(args)...);
    }

    [[nodiscard]] double AsDouble() const { return As<double>(); }

    [[nodiscard]] int AsInt() const { return As<int>(); }

    [[nodiscard]] unsigned long long AsULL() const { return As<unsigned long long>(); }

    [[nodiscard]] bool AsBool() const { return !(*this == "0" || this->AsLower() == "false"); }

    String & AppendEscaped(char c, bool inc_visible = true) {
      *this += MakeEscaped(c, inc_visible);
      return *this;
    }

    String & SetEscaped(char c, bool inc_visible = true) {
      *this = MakeEscaped(c, inc_visible);
      return *this;
    }

    String & AppendEscaped(const String & in, bool inc_visible = true) {
      *this += MakeEscaped(in, inc_visible);
      return *this;
    }

    String & SetEscaped(const String & in, bool inc_visible = true) {
      *this = MakeEscaped(in, inc_visible);
      return *this;
    }

    String & SetEscaped(bool inc_visible = true) {
      *this = MakeEscaped(*this, inc_visible);
      return *this;
    }

    [[nodiscard]] String AsEscaped(bool inc_visible = true) const {
      return MakeEscaped(*this, inc_visible);
    }

    String & AppendCSVSafe(const String & in) { return (*this += MakeCSVSafe(in)); }

    String & SetCSVSafe(const String & in) { return (*this = MakeCSVSafe(in)); }

    String & SetCSVSafe() { return (*this = MakeCSVSafe(*this)); }

    [[nodiscard]] String AsCSVSafe() const { return MakeCSVSafe(*this); }

    String & AppendWebSafe(const String & in, bool convert_space = false) {
      *this += MakeWebSafe(in, convert_space);
      return *this;
    }

    String & SetWebSafe(const String & in, bool convert_space = false) {
      *this = MakeWebSafe(in, convert_space);
      return *this;
    }

    String & SetWebSafe(bool convert_space = false) {
      *this = MakeWebSafe(*this, convert_space);
      return *this;
    }

    [[nodiscard]] String AsWebSafe(bool convert_space = false) const {
      return MakeWebSafe(*this, convert_space);
    }

    // <= Creating Literals =>
    template <typename T>
    String & AppendLiteral(const T & in) {
      return (*this += MakeLiteral(in));
    }

    template <typename T>
    String & SetLiteral(const T & in) {
      return (*this = MakeLiteral(in));
    }

    String & SetLiteral() { return (*this = MakeLiteral(*this)); }

    [[nodiscard]] String AsLiteral() const { return MakeLiteral(*this); }

    template <typename T>
    [[nodiscard]] T ConvertFromLiteral() const {
      return MakeFromLiteral<T>(*this);
    }

    [[nodiscard]] String ConvertStringFromLiteral(CharSet quotes="\"") const {
      return MakeStringFromLiteral(*this, quotes);
    }

    String & AppendUpper(const String & in) { return (*this += MakeUpper(in)); }

    String & SetUpper(const String & in) { return (*this = MakeUpper(in)); }

    String & SetUpper() { return (*this = MakeUpper(*this)); }

    String & SetUpperAt(size_t pos) {
      AssertPos_(pos);
      Get(pos) = static_cast<char>(std::toupper(static_cast<unsigned char>(Get(pos))));
      return *this;
    }

    [[nodiscard]] String AsUpper() const { return MakeUpper(*this); }

    String & AppendLower(const String & in) { return (*this += MakeLower(in)); }

    String & SetLower(const String & in) { return (*this = MakeLower(in)); }

    String & SetLower() { return (*this = MakeLower(*this)); }

    String & SetLowerAt(size_t pos) {
      AssertPos_(pos);
      Get(pos) = static_cast<char>(std::tolower(static_cast<unsigned char>(Get(pos))));
      return *this;
    }

    [[nodiscard]] String AsLower() const { return MakeLower(*this); }

    String & AppendTitleCase(const String & in) { return (*this += MakeTitleCase(in)); }

    String & SetTitleCase(const String & in) { return (*this = MakeTitleCase(in)); }

    String & SetTitleCase() { return (*this = MakeTitleCase(*this)); }

    [[nodiscard]] String AsTitleCase() const { return MakeTitleCase(*this); }

    String & SetPascalToCaps() { return (*this = PascalToCaps(*this)); }

    [[nodiscard]] String AsPascalToCaps() const { return PascalToCaps(*this); }

    String & AppendCount(int val, const String & item, const String & suffix = "s") {
      *this += MakeCount(val, item, suffix);
      return *this;
    }

    String & SetCount(int val, const String & item, const String & suffix = "s") {
      *this = MakeCount(val, item, suffix);
      return *this;
    }

    String & SetAsCount(int val, const String & suffix = "s") {
      *this = MakeCount(val, *this, suffix);
      return *this;
    }

    String & AppendHex(auto val, size_t min_width=1) {
      return (*this += MakeHexString(val, min_width));
    }

    String & SetHex(auto val, size_t min_width=1) {
      return (*this = MakeHexString(val, min_width));
    }

    String & AppendRoman(int val) { return (*this += MakeRoman(val)); }

    String & SetRoman(int val) { return (*this = MakeRoman(val)); }

    template <typename... Ts>
    String & AppendList(Ts &&... args) {
      return (*this += MakeList(std::forward<Ts>(args)...));
    }

    template <typename... Ts>
    String & SetList(Ts &&... args) {
      return (*this = MakeList(std::forward<Ts>(args)...));
    }

    template <typename... Ts>
    String & AppendArgList(Ts &&... args) {
      return (*this += MakeArgList(std::forward<Ts>(args)...));
    }

    template <typename... Ts>
    String & SetArgList(Ts &&... args) {
      return (*this = MakeArgList(std::forward<Ts>(args)...));
    }

    template <typename... Ts>
    String & AppendEnglishList(Ts &&... args) {
      return (*this += MakeEnglishList(std::forward<Ts>(args)...));
    }

    template <typename... Ts>
    String & SetEnglishList(Ts &&... args) {
      return (*this = MakeEnglishList(std::forward<Ts>(args)...));
    }

    template <typename CONTAINER_T>
    String & AppendQuotedList(const CONTAINER_T & container) {
      return (*this += MakeQuotedList(container));
    }

    template <typename CONTAINER_T>
    String & SetQuotedList(const CONTAINER_T & container) {
      return (*this = MakeQuotedList(container));
    }

    template <typename... ARG_Ts>
    String & AppendFormatted(const std::format_string<ARG_Ts...> & format, ARG_Ts &&... args) {
      return *this += MakeFormatted(format, std::forward<ARG_Ts>(args)...);
    }

    template <typename... ARG_Ts>
    String & SetFormatted(const std::format_string<ARG_Ts...> & format, ARG_Ts &&... args) {
      return *this = MakeFormatted(format, std::forward<ARG_Ts>(args)...);
    }

    String & AppendTrimFront(const String & in, const CharSet & chars = WhitespaceCharSet()) {
      return *this += MakeTrimFront(in, chars);
    }

    String & SetTrimFront(const String & in, const CharSet & chars = WhitespaceCharSet()) {
      return *this = MakeTrimFront(in, chars);
    }

    String & TrimFront(const CharSet & chars = WhitespaceCharSet()) {
      return *this = MakeTrimFront(*this, chars);
    }

    [[nodiscard]] String AsTrimFront(const CharSet & chars = WhitespaceCharSet()) const {
      return MakeTrimFront(*this, chars);
    }

    String & AppendTrimBack(const String & in, const CharSet & chars = WhitespaceCharSet()) {
      return *this += MakeTrimBack(in, chars);
    }

    String & SetTrimBack(const String & in, const CharSet & chars = WhitespaceCharSet()) {
      return *this = MakeTrimBack(in, chars);
    }

    String & TrimBack(const CharSet & chars = WhitespaceCharSet()) {
      return *this = MakeTrimBack(*this, chars);
    }

    [[nodiscard]] String AsTrimBack(const CharSet & chars = WhitespaceCharSet()) const {
      return MakeTrimBack(*this, chars);
    }

    String & AppendTrimmed(const String & in, const CharSet & chars = WhitespaceCharSet()) {
      return *this += MakeTrimmed(in, chars);
    }

    String & SetTrimmed(const String & in, const CharSet & chars = WhitespaceCharSet()) {
      return *this = MakeTrimmed(in, chars);
    }

    String & Trim(const CharSet & chars = WhitespaceCharSet()) {
      return *this = MakeTrimmed(*this, chars);
    }

    [[nodiscard]] String AsTrimmed(const CharSet & chars = WhitespaceCharSet()) const {
      return MakeTrimmed(*this, chars);
    }

    String & AppendCompressed(const String & in,
                              const CharSet & chars = WhitespaceCharSet(),
                              char compress_to      = ' ',
                              bool trim_start       = true,
                              bool trim_end         = true) {
      return *this += MakeCompressed(in, chars, compress_to, trim_start, trim_end);
    }

    String & SetCompressed(const String & in,
                           const CharSet & chars = WhitespaceCharSet(),
                           char compress_to      = ' ',
                           bool trim_start       = true,
                           bool trim_end         = true) {
      return *this = MakeCompressed(in, chars, compress_to, trim_start, trim_end);
    }

    /// Compress all consecutive instances from a set of chars to a single specified char.
    String & Compress(const CharSet & chars = WhitespaceCharSet(),
                      char compress_to      = ' ',
                      bool trim_start       = true,
                      bool trim_end         = true) {
      return *this = MakeCompressed(*this, chars, compress_to, trim_start, trim_end);
    }

    /// Compress multiple consecutive instances of whitespace to just one instance.
    String & Compress(char ch, bool trim_start = true, bool trim_end = true) {
      return *this = MakeCompressed(*this, ch, ch, trim_start, trim_end);
    }

    [[nodiscard]] String AsCompressed(const CharSet & chars = WhitespaceCharSet(),
                                      char compress_to      = ' ',
                                      bool trim_start       = true,
                                      bool trim_end         = true) const {
      return MakeCompressed(*this, chars, compress_to, trim_start, trim_end);
    }

    String & AppendFiltered(const String & in, const CharSet & chars) {
      return *this += MakeFiltered(in, chars);
    }

    String & SetFiltered(const String & in, const CharSet & chars) {
      return *this = MakeFiltered(in, chars);
    }

    String & Filter(const CharSet & chars) { return *this = MakeFiltered(*this, chars); }

    [[nodiscard]] String AsFiltered(const CharSet & chars) const {
      return MakeFiltered(*this, chars);
    }

    String & AppendRemoveChars(const String & in, const CharSet & chars) {
      return *this += MakeRemoveChars(in, chars);
    }

    String & SetRemoveChars(const String & in, const CharSet & chars) {
      return *this = MakeRemoveChars(in, chars);
    }

    String & RemoveChars(const CharSet & chars) { return *this = MakeRemoveChars(*this, chars); }

    [[nodiscard]] String AsRemoveChars(const CharSet & chars) const {
      return MakeRemoveChars(*this, chars);
    }

    String & AppendSlugify(String in) { return Append(std::move(in.Slugify())); }

    String & SetSlugify(String in) { return *this = std::move(in.Slugify()); }

    String & Slugify() {
      SetLower().RemovePunctuation().Compress().ReplaceAll(' ', '-');
      return *this;
    }

    [[nodiscard]] String AsSlugify() const { return MakeSlugify(*this); }

    template <typename CONTAINER_T>
    String & AppendJoin(const CONTAINER_T & container,
                        const String & delim = "",
                        String open          = "",
                        String close         = "") {
      *this += Join(container, delim, open, close);
      return *this;
    }

    template <typename CONTAINER_T>
    String & SetJoin(const CONTAINER_T & container,
                     const String & delim = "",
                     String open          = "",
                     String close         = "") {
      *this = Join(container, delim, open, close);
      return *this;
    }

    template <typename... ARG_Ts>
    [[nodiscard]] static String Make(ARG_Ts &&... args) {
      if constexpr (sizeof...(args) == 0) {
        return {};
      } else {
        std::stringstream ss;
        (ss << ... << String::Convert_(std::forward<ARG_Ts>(args)));
        return ss.str();
      }
    }

    [[nodiscard]] static String Make(const std::string & in_str) { return String(in_str); }

    [[nodiscard]] static String Make(std::string && in_str) { return String(std::move(in_str)); }

    [[nodiscard]] static const String & Make(const emp::String & in_str) { return in_str; }

    [[nodiscard]] static String Make(emp::String && in_str) { return std::move(in_str); }

    // <= ANSI manipulations =>
    [[nodiscard]] String AsANSIBold() const { return emp::ANSI::MakeBold(*this); }

    String & SetANSIBold() { return *this = AsANSIBold(); }

    String & AppendANSIBold(std::string_view sv) { return *this += emp::ANSI::MakeBold(sv); }

    [[nodiscard]] String AsANSIFaint() const { return emp::ANSI::MakeFaint(*this); }

    String & SetANSIFaint() { return *this = AsANSIFaint(); }

    String & AppendANSIFaint(std::string_view sv) { return *this += emp::ANSI::MakeFaint(sv); }

    [[nodiscard]] String AsANSIItalic() const { return emp::ANSI::MakeItalic(*this); }

    String & SetANSIItalic() { return *this = AsANSIItalic(); }

    String & AppendANSIItalic(std::string_view sv) { return *this += emp::ANSI::MakeItalic(sv); }

    [[nodiscard]] String AsANSIUnderline() const { return emp::ANSI::MakeUnderline(*this); }

    String & SetANSIUnderline() { return *this = AsANSIUnderline(); }

    String & AppendANSIUnderline(std::string_view sv) {
      return *this += emp::ANSI::MakeUnderline(sv);
    }

    [[nodiscard]] String AsANSISlowBlink() const { return emp::ANSI::MakeSlowBlink(*this); }

    String & SetANSISlowBlink() { return *this = AsANSISlowBlink(); }

    String & AppendANSISlowBlink(std::string_view sv) {
      return *this += emp::ANSI::MakeSlowBlink(sv);
    }

    [[nodiscard]] String AsANSIBlink() const { return emp::ANSI::MakeBlink(*this); }

    String & SetANSIBlink() { return *this = AsANSIBlink(); }

    String & AppendANSIBlink(std::string_view sv) { return *this += emp::ANSI::MakeBlink(sv); }

    [[nodiscard]] String AsANSIReverse() const { return emp::ANSI::MakeReverse(*this); }

    String & SetANSIReverse() { return *this = AsANSIReverse(); }

    String & AppendANSIReverse(std::string_view sv) { return *this += emp::ANSI::MakeReverse(sv); }

    [[nodiscard]] String AsANSIStrike() const { return emp::ANSI::MakeStrike(*this); }

    String & SetANSIStrike() { return *this = AsANSIStrike(); }

    String & AppendANSIStrike(std::string_view sv) { return *this += emp::ANSI::MakeStrike(sv); }

    [[nodiscard]] String AsANSIBlack() const { return emp::ANSI::MakeBlack(*this); }

    String & SetANSIBlack() { return *this = AsANSIBlack(); }

    String & AppendANSIBlack(std::string_view sv) { return *this += emp::ANSI::MakeBlack(sv); }

    [[nodiscard]] String AsANSIRed() const { return emp::ANSI::MakeRed(*this); }

    String & SetANSIRed() { return *this = AsANSIRed(); }

    String & AppendANSIRed(std::string_view sv) { return *this += emp::ANSI::MakeRed(sv); }

    [[nodiscard]] String AsANSIGreen() const { return emp::ANSI::MakeGreen(*this); }

    String & SetANSIGreen() { return *this = AsANSIGreen(); }

    String & AppendANSIGreen(std::string_view sv) { return *this += emp::ANSI::MakeGreen(sv); }

    [[nodiscard]] String AsANSIYellow() const { return emp::ANSI::MakeYellow(*this); }

    String & SetANSIYellow() { return *this = AsANSIYellow(); }

    String & AppendANSIYellow(std::string_view sv) { return *this += emp::ANSI::MakeYellow(sv); }

    [[nodiscard]] String AsANSIBlue() const { return emp::ANSI::MakeBlue(*this); }

    String & SetANSIBlue() { return *this = AsANSIBlue(); }

    String & AppendANSIBlue(std::string_view sv) { return *this += emp::ANSI::MakeBlue(sv); }

    [[nodiscard]] String AsANSIMagenta() const { return emp::ANSI::MakeMagenta(*this); }

    String & SetANSIMagenta() { return *this = AsANSIMagenta(); }

    String & AppendANSIMagenta(std::string_view sv) { return *this += emp::ANSI::MakeMagenta(sv); }

    [[nodiscard]] String AsANSICyan() const { return emp::ANSI::MakeCyan(*this); }

    String & SetANSICyan() { return *this = AsANSICyan(); }

    String & AppendANSICyan(std::string_view sv) { return *this += emp::ANSI::MakeCyan(sv); }

    [[nodiscard]] String AsANSIWhite() const { return emp::ANSI::MakeWhite(*this); }

    String & SetANSIWhite() { return *this = AsANSIWhite(); }

    String & AppendANSIWhite(std::string_view sv) { return *this += emp::ANSI::MakeWhite(sv); }

    [[nodiscard]] String AsANSIBrightBlack() const { return emp::ANSI::MakeBrightBlack(*this); }

    String & SetANSIBrightBlack() { return *this = AsANSIBrightBlack(); }

    String & AppendANSIBrightBlack(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightBlack(sv);
    }

    [[nodiscard]] String AsANSIBrightRed() const { return emp::ANSI::MakeBrightRed(*this); }

    String & SetANSIBrightRed() { return *this = AsANSIBrightRed(); }

    String & AppendANSIBrightRed(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightRed(sv);
    }

    [[nodiscard]] String AsANSIBrightGreen() const { return emp::ANSI::MakeBrightGreen(*this); }

    String & SetANSIBrightGreen() { return *this = AsANSIBrightGreen(); }

    String & AppendANSIBrightGreen(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightGreen(sv);
    }

    [[nodiscard]] String AsANSIBrightYellow() const { return emp::ANSI::MakeBrightYellow(*this); }

    String & SetANSIBrightYellow() { return *this = AsANSIBrightYellow(); }

    String & AppendANSIBrightYellow(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightYellow(sv);
    }

    [[nodiscard]] String AsANSIBrightBlue() const { return emp::ANSI::MakeBrightBlue(*this); }

    String & SetANSIBrightBlue() { return *this = AsANSIBrightBlue(); }

    String & AppendANSIBrightBlue(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightBlue(sv);
    }

    [[nodiscard]] String AsANSIBrightMagenta() const { return emp::ANSI::MakeBrightMagenta(*this); }

    String & SetANSIBrightMagenta() { return *this = AsANSIBrightMagenta(); }

    String & AppendANSIBrightMagenta(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightMagenta(sv);
    }

    [[nodiscard]] String AsANSIBrightCyan() const { return emp::ANSI::MakeBrightCyan(*this); }

    String & SetANSIBrightCyan() { return *this = AsANSIBrightCyan(); }

    String & AppendANSIBrightCyan(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightCyan(sv);
    }

    [[nodiscard]] String AsANSIBrightWhite() const { return emp::ANSI::MakeBrightWhite(*this); }

    String & SetANSIBrightWhite() { return *this = AsANSIBrightWhite(); }

    String & AppendANSIBrightWhite(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightWhite(sv);
    }

    [[nodiscard]] String AsANSIBlackBG() const { return emp::ANSI::MakeBlackBG(*this); }

    String & SetANSIBlackBG() { return *this = AsANSIBlackBG(); }

    String & AppendANSIBlackBG(std::string_view sv) { return *this += emp::ANSI::MakeBlackBG(sv); }

    [[nodiscard]] String AsANSIRedBG() const { return emp::ANSI::MakeRedBG(*this); }

    String & SetANSIRedBG() { return *this = AsANSIRedBG(); }

    String & AppendANSIRedBG(std::string_view sv) { return *this += emp::ANSI::MakeRedBG(sv); }

    [[nodiscard]] String AsANSIGreenBG() const { return emp::ANSI::MakeGreenBG(*this); }

    String & SetANSIGreenBG() { return *this = AsANSIGreenBG(); }

    String & AppendANSIGreenBG(std::string_view sv) { return *this += emp::ANSI::MakeGreenBG(sv); }

    [[nodiscard]] String AsANSIYellowBG() const { return emp::ANSI::MakeYellowBG(*this); }

    String & SetANSIYellowBG() { return *this = AsANSIYellowBG(); }

    String & AppendANSIYellowBG(std::string_view sv) {
      return *this += emp::ANSI::MakeYellowBG(sv);
    }

    [[nodiscard]] String AsANSIBlueBG() const { return emp::ANSI::MakeBlueBG(*this); }

    String & SetANSIBlueBG() { return *this = AsANSIBlueBG(); }

    String & AppendANSIBlueBG(std::string_view sv) { return *this += emp::ANSI::MakeBlueBG(sv); }

    [[nodiscard]] String AsANSIMagentaBG() const { return emp::ANSI::MakeMagentaBG(*this); }

    String & SetANSIMagentaBG() { return *this = AsANSIMagentaBG(); }

    String & AppendANSIMagentaBG(std::string_view sv) {
      return *this += emp::ANSI::MakeMagentaBG(sv);
    }

    [[nodiscard]] String AsANSICyanBG() const { return emp::ANSI::MakeCyanBG(*this); }

    String & SetANSICyanBG() { return *this = AsANSICyanBG(); }

    String & AppendANSICyanBG(std::string_view sv) { return *this += emp::ANSI::MakeCyanBG(sv); }

    [[nodiscard]] String AsANSIWhiteBG() const { return emp::ANSI::MakeWhiteBG(*this); }

    String & SetANSIWhiteBG() { return *this = AsANSIWhiteBG(); }

    String & AppendANSIWhiteBG(std::string_view sv) { return *this += emp::ANSI::MakeWhiteBG(sv); }

    [[nodiscard]] String AsANSIBrightBlackBG() const { return emp::ANSI::MakeBrightBlackBG(*this); }

    String & SetANSIBrightBlackBG() { return *this = AsANSIBrightBlackBG(); }

    String & AppendANSIBrightBlackBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightBlackBG(sv);
    }

    [[nodiscard]] String AsANSIBrightRedBG() const { return emp::ANSI::MakeBrightRedBG(*this); }

    String & SetANSIBrightRedBG() { return *this = AsANSIBrightRedBG(); }

    String & AppendANSIBrightRedBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightRedBG(sv);
    }

    [[nodiscard]] String AsANSIBrightGreenBG() const { return emp::ANSI::MakeBrightGreenBG(*this); }

    String & SetANSIBrightGreenBG() { return *this = AsANSIBrightGreenBG(); }

    String & AppendANSIBrightGreenBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightGreenBG(sv);
    }

    [[nodiscard]] String AsANSIBrightYellowBG() const {
      return emp::ANSI::MakeBrightYellowBG(*this);
    }

    String & SetANSIBrightYellowBG() { return *this = AsANSIBrightYellowBG(); }

    String & AppendANSIBrightYellowBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightYellowBG(sv);
    }

    [[nodiscard]] String AsANSIBrightBlueBG() const { return emp::ANSI::MakeBrightBlueBG(*this); }

    String & SetANSIBrightBlueBG() { return *this = AsANSIBrightBlueBG(); }

    String & AppendANSIBrightBlueBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightBlueBG(sv);
    }

    [[nodiscard]] String AsANSIBrightMagentaBG() const {
      return emp::ANSI::MakeBrightMagentaBG(*this);
    }

    String & SetANSIBrightMagentaBG() { return *this = AsANSIBrightMagentaBG(); }

    String & AppendANSIBrightMagentaBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightMagentaBG(sv);
    }

    [[nodiscard]] String AsANSIBrightCyanBG() const { return emp::ANSI::MakeBrightCyanBG(*this); }

    String & SetANSIBrightCyanBG() { return *this = AsANSIBrightCyanBG(); }

    String & AppendANSIBrightCyanBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightCyanBG(sv);
    }

    [[nodiscard]] String AsANSIBrightWhiteBG() const { return emp::ANSI::MakeBrightWhiteBG(*this); }

    String & SetANSIBrightWhiteBG() { return *this = AsANSIBrightWhiteBG(); }

    String & AppendANSIBrightWhiteBG(std::string_view sv) {
      return *this += emp::ANSI::MakeBrightWhiteBG(sv);
    }
  };

  ////////////////////////////////////////////////////////////////////////////
  //
  //    FUNCTION DEFINITIONS
  //
  ////////////////////////////////////////////////////////////////////////////

  /// Determine if this string represents a proper number.
  bool String::IsNumber(bool allow_float) const {
    if (empty()) { return false; }  // If string is empty, not a number!

    size_t pos = 0;
    if (HasOneOfAt("+-", pos)) { ++pos; }        // Allow leading +/-
    const size_t digit_start = pos;
    while (HasDigitAt(pos)) { ++pos; }           // Any number of digits (none is okay)
    bool has_mantissa = pos != digit_start;
    if (allow_float && HasCharAt('.', pos)) {    // If a DECIMAL PLACE, look for more digits.
      ++pos;                                     // Skip over the dot.
      if (!HasDigitAt(pos++)) { return false; }  // Must have at least one digit after '.'
      has_mantissa = true;
      while (HasDigitAt(pos)) { ++pos; }         // Any number of digits is okay.
    }
    if (!has_mantissa) { return false; }
    if (allow_float && HasOneOfAt("eE", pos)) {  // If there's an e... SCIENTIFIC NOTATION!
      ++pos;                                     // Skip over the e.
      if (HasOneOfAt("+-", pos)) { ++pos; }      // skip leading +/-
      if (!HasDigitAt(pos++)) { return false; }  // Must have at least one digit after 'e'
      while (HasDigitAt(pos)) { ++pos; }         // Allow for MORE digits.
    }
    // If we've made it to the end of the string AND there was at least one digit, success!
    return (pos == size()) && HasDigit();
  }

  // Given the start position of a quote, find where it ends; marks must be identical
  size_t String::FindQuoteMatch(size_t pos) const {
    const char mark = Get(pos);
    while (++pos < size()) {
      if (Get(pos) == '\\') {  // Skip escaped characters in quotes
        ++pos;
        continue;
      }
      if (Get(pos) == mark) { return pos; }  // Found match!
    }
    return npos;  // Not found.
  }

  // Given the start position of a quote, find where it ends; marks must be identical
  size_t String::RFindQuoteMatch(size_t pos) const {
    if (pos >= size()) { pos = size() - 1; }
    const char mark = Get(pos);
    while (--pos < size()) {
      if (Get(pos) == mark) {  // Found possible match! See if it is escaped...
        size_t esc_count = 0;
        while ((pos > esc_count) && Get(pos - esc_count - 1) == '\\') { esc_count++; }
        if (esc_count % 2 == 0) { return pos; }
      }
    }
    return npos;  // Not found.
  }

  // Given an open parenthesis, find where it closes (including nesting).  Marks must be different.
  size_t String::FindParenMatch(size_t pos, const Syntax & syntax) const {
    const char open = Get(pos);
    if (!syntax.IsParen(open)) {
      return npos;  // Not a paren that we know!
    }
    const char close  = syntax.GetMatch(open);
    size_t open_count = 1;
    while (++pos < size()) {
      const char c = Get(pos);
      if (c == open) {
        ++open_count;
      } else if (c == close) {
        if (--open_count == 0) { return pos; }
      } else if (syntax.IsQuote(c)) {
        pos = FindQuoteMatch(pos);
        if (pos == npos) { return npos; }
      }
    }

    return npos;
  }

  // Given an open parenthesis, find where it closes (including nesting).  Marks must be different.
  size_t String::RFindParenMatch(size_t pos, const Syntax & syntax) const {
    if (pos >= size()) { pos = size() - 1; }
    const char open = Get(pos);
    if (!syntax.IsParen(open)) {
      return npos;  // Not a paren that we know!
    }
    const char close  = syntax.GetMatch(open);
    size_t open_count = 1;
    while (--pos < size()) {
      const char c = Get(pos);
      if (c == open) {
        ++open_count;
      } else if (c == close) {
        if (--open_count == 0) { return pos; }
      } else if (syntax.IsQuote(c)) {
        pos = RFindQuoteMatch(pos);
        if (pos == npos) { return npos; }
      }
    }

    return npos;
  }

  size_t String::FindMatch(size_t pos, const Syntax & syntax) const {
    if (syntax.IsQuote(Get(pos))) { return FindQuoteMatch(pos); }
    if (syntax.IsParen(Get(pos))) { return FindParenMatch(pos, syntax); }
    return npos;
  }

  size_t String::RFindMatch(size_t pos, const Syntax & syntax) const {
    if (pos >= size()) { pos = size() - 1; }
    if (syntax.IsQuote(Get(pos))) { return RFindQuoteMatch(pos); }
    if (syntax.IsParen(Get(pos))) { return RFindParenMatch(pos, syntax); }
    return npos;
  }

  // A version of string::find() with single chars that can skip over quotes/parens.
  size_t String::Find(char target, size_t start, const Syntax & syntax) const {
    // Make sure found_pos is not in a quote and/or parens; adjust as needed!
    for (size_t pos = start; pos < size(); ++pos) {
      if (Get(pos) == target) { return pos; }
      if (syntax.IsQuote(Get(pos))) {
        pos = FindQuoteMatch(pos);
        if (pos == npos) { return npos; }
      } else if (syntax.IsParen(Get(pos))) {
        pos = FindParenMatch(pos, syntax);
        if (pos == npos) { return npos; }
      }
    }

    return npos;
  }

  // A version of string::find() with single chars that can skip over quotes.
  size_t String::RFind(char target, size_t start, const Syntax & syntax) const {
    if (start >= size()) { start = size() - 1; }
    // Make sure found_pos is not in a quote and/or parens; adjust as needed!
    for (size_t pos = start; pos < size(); --pos) {
      if (Get(pos) == target) { return pos; }
      if (syntax.IsQuote(Get(pos))) {
        pos = RFindQuoteMatch(pos);
        if (pos == npos) { return npos; }
      } else if (syntax.IsParen(Get(pos))) {
        pos = RFindParenMatch(pos, syntax);
        if (pos == npos) { return npos; }
      }
    }

    return npos;
  }

  // A version of string::find() that can skip over quotes.
  size_t String::Find(const String & target, size_t start, const Syntax & syntax) const {
    size_t found_pos = find(target, start);
    if (syntax.GetCount() == 0) { return found_pos; }

    // Make sure found_pos is not in a quote and/or parens; adjust as needed!
    for (size_t scan_pos = 0; scan_pos < found_pos && found_pos != npos; scan_pos++) {
      // Skip quotes, if needed...
      if (syntax.IsQuote(Get(scan_pos))) {
        scan_pos = FindQuoteMatch(scan_pos);
        if (scan_pos == npos) { return npos; }
        if (found_pos < scan_pos) { found_pos = find(target, scan_pos); }
      } else if (syntax.IsParen(Get(scan_pos))) {
        scan_pos = FindParenMatch(scan_pos, syntax);
        if (scan_pos == npos) { return npos; }
        if (found_pos < scan_pos) { found_pos = find(target, scan_pos); }
      }
    }

    return found_pos;
  }

  // A version of string::find() that can skip over quotes.
  size_t String::RFind(const String & target, size_t start, const Syntax & syntax) const {
    if (start >= size()) { start = size() - 1; }
    size_t found_pos = rfind(target, start);
    if (syntax.GetCount() == 0) { return found_pos; }

    // Make sure found_pos is not in a quote and/or parens; adjust as needed!
    for (size_t scan_pos = size() - 1; scan_pos > found_pos && found_pos != npos; scan_pos--) {
      // Skip quotes, if needed...
      if (syntax.IsQuote(Get(scan_pos))) {
        scan_pos = RFindQuoteMatch(scan_pos);
        if (scan_pos == npos) { return npos; }
        if (found_pos > scan_pos) { found_pos = rfind(target, scan_pos); }
      } else if (syntax.IsParen(Get(scan_pos))) {
        scan_pos = RFindParenMatch(scan_pos, syntax);
        if (scan_pos == npos) { return npos; }
        if (found_pos > scan_pos) { found_pos = rfind(target, scan_pos); }
      }
    }

    return found_pos;
  }

  // Find any of a set of characters.
  size_t String::Find(const CharSet & char_set, size_t start, const Syntax & syntax) const {
    // Make sure found_pos is not in a quote and/or parens; adjust as needed!
    for (size_t pos = start; pos < size(); ++pos) {
      if (char_set.Has(Get(pos))) { return pos; }
      if (syntax.IsQuote(Get(pos))) {
        pos = FindQuoteMatch(pos);
        if (pos == npos) { return npos; }
      } else if (syntax.IsParen(Get(pos))) {
        pos = FindParenMatch(pos, syntax);
        if (pos == npos) { return npos; }
      }
    }

    return npos;
  }

  // Find any of a set of characters.
  size_t String::RFind(const CharSet & char_set, size_t start, const Syntax & syntax) const {
    if (start >= size()) { start = size() - 1; }
    // Make sure found_pos is not in a quote and/or parens; adjust as needed!
    for (size_t pos = start; pos < size(); --pos) {
      if (char_set.Has(Get(pos))) { return pos; }
      if (syntax.IsQuote(Get(pos))) {
        pos = RFindQuoteMatch(pos);
        if (pos == npos) { return npos; }
      } else if (syntax.IsParen(Get(pos))) {
        pos = RFindParenMatch(pos, syntax);
        if (pos == npos) { return npos; }
      }
    }

    return npos;
  }

  void String::FindAll(char target, emp::vector<size_t> & results, const Syntax & syntax) const {
    results.resize(0);
    for (size_t pos = 0; pos < size(); ++pos) {
      if (Get(pos) == target) { results.push_back(pos); }

      // Skip quotes, if needed...
      if (syntax.IsQuote(Get(pos))) {
        pos = FindQuoteMatch(pos);
        if (pos == npos) { return; }
      } else if (syntax.IsParen(Get(pos))) {
        pos = FindParenMatch(pos, syntax);
        if (pos == npos) { return; }
      }
    }
  }

  emp::vector<size_t> String::FindAll(char target, const Syntax & syntax) const {
    emp::vector<size_t> out;
    FindAll(target, out, syntax);
    return out;
  }

  template <typename... Ts>
  size_t String::FindAnyOfFrom(size_t start, const String & test1, Ts... tests) const {
    if constexpr (sizeof...(Ts) == 0) {
      return find(test1, start);
    } else {
      const size_t pos1 = find(test1, start);
      const size_t pos2 = FindAnyOfFrom(start, tests...);
      return std::min(pos1, pos2);
    }
  }

  template <typename T, typename... Ts>
  size_t String::FindAnyOf(T test1, Ts... tests) const {
    // If an offset is provided, use it.
    if constexpr (std::is_arithmetic_v<T>) {
      return FindAnyOfFrom(test1, std::forward<Ts>(tests)...);
    } else {
      return FindAnyOfFrom(0, test1, std::forward<Ts>(tests)...);
    }
  }

  // Find an whole identifier (same as find, but cannot have letter, digit or '_' before or after.)
  size_t String::FindID(const String & target, size_t start, const Syntax & syntax) const {
    if (target.empty()) { return npos; }
    size_t pos = Find(target, start, syntax);
    while (pos != npos) {
      const bool before_ok   = (pos == 0) || !is_idchar(Get(pos - 1));
      const size_t after_pos = pos + target.size();
      const bool after_ok    = (after_pos == size()) || !is_idchar(Get(after_pos));
      if (before_ok && after_ok) { return pos; }

      pos = Find(target, pos + target.size(), syntax);
    }

    return npos;
  }

  // Pop functions...

  bool String::PopIf(char c) {
    if (!empty() && Get(0) == c) {
      erase(0, 1);
      return true;
    }
    return false;
  }

  bool String::PopIf(const String & in) {
    if (in.empty()) { return false; }
    if (HasPrefix(in)) {
      PopFixed(in.size());
      return true;
    }
    return false;
  }

  /// Pop the next character if it is any of the provided chars.  Return true/false if popped.
  bool String::PopIfAny(CharSet chars) {
    if (!empty() && chars.Has(Get(0))) {
      erase(0, 1);
      return true;
    }
    return false;
  }

  /// Pop the entire string.
  String String::PopAll() {
    String out;
    swap(out);
    return out;
  }

  /// Pop a segment from the beginning of a string as another string, shortening original.
  String String::PopFixed(size_t end_pos, size_t delim_size) {
    if (end_pos == 0) {
      erase(0, std::min(delim_size, size()));
      return "";
    }
    if (end_pos >= size()) { return PopAll(); }  // Popping everything!

    String out = substr(0, end_pos);  // Copy up to the delimiter for output
    erase(0, end_pos + delim_size);   // Delete output string AND delimiter
    return out;
  }

  /// Remove a prefix of the string (up to a specified delimiter) and return it.  If the
  /// delimiter is not found, return the entire string and clear it.
  String String::Pop(CharSet chars, const Syntax & syntax) {
    const size_t pop_end    = Find(chars, 0, syntax);
    const size_t delim_size = pop_end == npos ? 0 : 1;
    return PopFixed(pop_end, delim_size);
  }

  /// Remove a prefix of the string (up to a specified delimiter) and return it.  If the
  /// delimiter is not found, return the entire string and clear it.
  String String::PopTo(const String & delim, const Syntax & syntax) {
    if (delim.empty()) { return ""; }
    return PopFixed(Find(delim, 0, syntax), delim.size());
  }

  String String::PopQuote(const Syntax & syntax) {
    if (!syntax.IsQuote(Get(0))) { return {}; }
    const size_t end_pos = FindQuoteMatch(0);
    return (end_pos == std::string::npos) ? "" : PopFixed(end_pos + 1);
  }

  String String::PopParen(const Syntax & syntax) {
    const size_t end_pos = FindParenMatch(0, syntax);
    return (end_pos == std::string::npos) ? "" : PopFixed(end_pos + 1);
  }

  String String::PopLiteralSigned() {
    size_t int_size = 0;
    if (HasCharAt('-', 0) || HasCharAt('+', 0)) { ++int_size; }
    const size_t digit_start = int_size;
    while (HasDigitAt(int_size)) { ++int_size; }
    if (int_size == digit_start) { return ""; }
    return PopFixed(int_size);
  }

  String String::PopLiteralUnsigned() {
    size_t uint_size = 0;
    while (HasDigitAt(uint_size)) { ++uint_size; }
    return PopFixed(uint_size);
  }

  String String::PopLiteralFloat() {
    if (empty()) { return ""; }  // If string is empty, not a number!
    size_t pos = 0;
    if (HasOneOfAt("+-", pos)) { ++pos; }     // Allow leading +/-
    const size_t digit_start = pos;
    while (HasDigitAt(pos)) { ++pos; }        // Any number of digits (none is okay)
    bool has_mantissa = pos != digit_start;
    if (HasCharAt('.', pos)) {                // If DECIMAL POINT, look for more digits.
      ++pos;                                  // Skip over the dot.
      if (!HasDigitAt(pos++)) { return ""; }  // Must have at least one digit after '.'
      has_mantissa = true;
      while (HasDigitAt(pos)) { ++pos; }      // Any number of digits is okay.
    }
    if (!has_mantissa) { return ""; }
    if (HasOneOfAt("eE", pos)) {              // If e or E... SCIENTIFIC NOTATION!
      ++pos;                                  // Skip over the e.
      if (HasOneOfAt("+-", pos)) { ++pos; }   // skip leading +/-
      if (!HasDigitAt(pos++)) { return ""; }  // Must have at least one digit after 'e'
      while (HasDigitAt(pos)) { ++pos; }      // Allow for MORE digits.
    }
    return PopFixed(pos);
  }

  template <typename T>
  String String::PopLiteral(const Syntax & syntax) {
    if constexpr (std::is_same_v<char, T>) {
      return PopLiteralChar(syntax);
    } else if constexpr (std::is_base_of_v<std::string, T>) {
      return PopQuote(syntax);
    } else if constexpr (std::is_floating_point_v<T>) {
      return PopLiteralFloat();
    } else if constexpr (std::is_unsigned_v<T>) {
      return PopLiteralUnsigned();
    } else if constexpr (std::is_signed_v<T>) {
      return PopLiteralSigned();
    } else {
      static_assert(emp::dependent_false<T>(), "Invalid conversion for PopLiteral()");
    }

    return "";
  }

  template <typename T>
  T String::PopFromLiteral(const Syntax & syntax) {
    return MakeFromLiteral<T>(PopLiteral<T>(syntax));
  }

  // Scanning that converts type.
  int String::ScanAsInt(size_t & pos) const {
    int result         = 0;
    constexpr int BASE = 10;
    while (pos < size() && is_digit(Get(pos))) {
      const int digit = Get(pos) - '0';
      const bool overflow = result > (std::numeric_limits<int>::max() - digit) / BASE;
      if (overflow) {
        while (pos < size() && is_digit(Get(pos))) { ++pos; }
        return std::numeric_limits<int>::max();
      }
      result = result * BASE + digit;
      ++pos;
    }
    return result;
  }

  // ------ Transformations into non-Strings ------

  /// @brief Cut up a string based on the provided delimiter; fill them in to the provided vector.
  /// @param out_set destination vector
  /// @param delim delimiter to split on (default: ",")
  /// @param syntax identify quotes and parens that should be kept together.
  /// @param trim_whitespace Should whitespace around delim or assign be ignored? (default: true)
  template <typename DELIM_T>
  void String::Slice(emp::vector<String> & out_set,
                     const DELIM_T & delim,
                     const Syntax & syntax,
                     bool trim_whitespace) const {
    out_set.clear();
    if (empty()) {
      return;  // Nothing to set!
    }

    size_t delim_size = 1;
    if constexpr (!std::same_as<std::remove_cvref_t<DELIM_T>, char>
                  && !std::same_as<std::remove_cvref_t<DELIM_T>, CharSet>) {
      const std::string_view delim_view{delim};
      if (delim_view.empty()) { return; }
      delim_size = delim_view.size();
    }

    size_t start_pos = 0;
    size_t found_pos = Find(delim, 0, syntax);
    while (found_pos != npos) {
      out_set.push_back(GetRange(start_pos, found_pos));
      if (trim_whitespace) { out_set.back().Trim(); }
      start_pos = found_pos + delim_size;
      found_pos = Find(delim, start_pos, syntax);
    }
    out_set.push_back(GetRange(start_pos, size()));
    if (trim_whitespace) { out_set.back().Trim(); }
  }

  /// @brief Slice a String on a delimiter; return a vector of results.
  /// @note May be less efficient, but easier than other version of Slice()
  /// @param delim delimiter to split on (default: ",")
  /// @param syntax identify quotes and parens that should be kept together.
  /// @param trim_whitespace Should whitespace around delim or assign be ignored? (default: true)
  template <typename DELIM_T>
  emp::vector<String> String::Slice(const DELIM_T & delim,
                                    const Syntax & syntax,
                                    bool trim_whitespace) const {
    emp::vector<String> result;
    Slice(result, delim, syntax, trim_whitespace);
    return result;
  }

  /// @brief Fill vector out_set of string_views based on the provided delimiter.
  /// @param out_set destination vector
  /// @param delim delimiter to split on (default: ",")
  /// @param syntax identify quotes and parens that should be kept together.
  void String::ViewSlices(emp::vector<std::string_view> & out_set,
                          const String & delim,
                          const Syntax & syntax) const {
    out_set.resize(0);
    if (delim.empty()) { return; }
    if (empty()) {
      return;  // Nothing to set!
    }

    size_t start_pos = 0;
    size_t found_pos = Find(delim, 0, syntax);
    while (found_pos < size()) {
      out_set.push_back(ViewRange(start_pos, found_pos));
      start_pos = found_pos + delim.size();
      found_pos = Find(delim, start_pos, syntax);
    }
    out_set.push_back(View(start_pos));
  }

  /// @brief Generate vector of string_views based on the provided delimiter.
  /// @param delim delimiter to split on (default: ",")
  /// @param syntax identify quotes and parens that should be kept together.
  [[nodiscard]] emp::vector<std::string_view> String::ViewSlices(const String & delim,
                                                                 const Syntax & syntax) const {
    emp::vector<std::string_view> result;
    ViewSlices(result, delim, syntax);
    return result;
  }

  /// @brief Slice a string and treat each section as an assignment; place results in provided map.
  /// @param delim delimiter to split on (default ',')
  /// @param assign_op separator for left and right side of assignment (default: "=")
  /// @param syntax identify quotes and parens that should be kept together.
  /// @param trim_whitespace Should whitespace around delim or assign be ignored? (default: true)
  void String::SliceAssign(std::map<String, String> & result_map,
                           const String & delim,
                           const String & assign_op,
                           const Syntax & syntax,
                           bool trim_whitespace) const {
    auto assign_set = Slice(delim, syntax, false);
    for (auto setting : assign_set) {
      if (setting.OnlyWhitespace()) {
        continue;  // Skip blank settings (especially at the end).
      }

      // Remove any extra spaces around parsed values.
      String var_name = setting.PopTo(assign_op);
      if (trim_whitespace) {
        var_name.Trim();
        setting.Trim();
      }
      if (setting.empty()) {
        std::stringstream msg;
        msg << "No assignment found in slice_assign() for: " << var_name;
        emp::notify::Exception("emp::string_utils::slice_assign::missing_assign",
                               msg.str(),
                               var_name);
      }
      result_map[var_name] = setting;
    }
  }

  /// @brief Slice a string and treat each section as an assignment; fill out a map and return it.
  /// @param delim delimiter to split on (default ',')
  /// @param assign_op separator for left and right side of assignment (default: "=")
  /// @param syntax identify quotes and parens that should be kept together.
  /// @param trim_whitespace Should whitespace around delim or assign be ignored? (default: true)
  std::map<String, String> String::SliceAssign(const String & delim,
                                               const String & assign_op,
                                               const Syntax & syntax,
                                               bool trim_whitespace) const {
    std::map<String, String> result_map;
    SliceAssign(result_map, delim, assign_op, syntax, trim_whitespace);
    return result_map;
  }

  // Replace all instance of one character with another, from starting point.
  // Return number of changes made.
  size_t String::ReplaceAll(char from, char to, size_t start) {
    size_t count = 0;
    for (size_t pos = find(from, start); pos != npos; pos = find(from, pos + 1)) {
      Get(pos) = to;
      ++count;
    }
    return count;
  }

  // Replace all instance of one string with another, from starting point.
  // Return number of changes made.
  size_t String::ReplaceAll(const String & from, const String & to, size_t start) {
    if (from.empty()) { return 0; }
    size_t count = 0;
    for (size_t pos = find(from, start); pos != npos; pos = find(from, pos + to.size())) {
      replace(pos, from.size(), to);
      ++count;
    }
    return count;
  }

  // Replace all members from one character set with a specific char, from starting point.
  // Return number of changes made.
  String & String::ReplaceSet(CharSet from, char to, size_t start) {
    for (size_t pos = Find(from, start); pos != npos; pos = Find(from, pos + 1)) {
      operator[](pos) = to;
    }
    return *this;
  }

  /// Find any instances of ${X} and replace with dictionary lookup of X in this variable
  template <typename MAP_T>
  String String::AsReplaceVars(const MAP_T & var_map,
                               const String & symbol,
                               const Syntax & syntax) const {
    String out(*this);
    return out.SetReplaceVars(var_map, symbol, syntax);
  }

  /// Find any instances of ${X} and replace with dictionary lookup of X in this variable
  template <typename MAP_T>
  String & String::SetReplaceVars(const MAP_T & var_map,
                                  const String & symbol,
                                  const Syntax & syntax) {
    if (symbol.empty()) { return *this; }

    size_t pos = Find(symbol, 0, syntax);
    while (pos != npos) {
      const size_t symbol_end = pos + symbol.size();
      if (HasAt(symbol, symbol_end)) {  // Compress two symbols (e.g., "$$") into one (e.g. "$")
        erase(pos, symbol.size());
        pos = Find(symbol, pos + symbol.size(), syntax);
        continue;
      }
      if (Get(symbol_end) != '{') {
        pos = Find(symbol, symbol_end, syntax);
        continue;  // Eval must be surrounded by braces.
      }

      // If we made it this far, we have a starting match!
      const size_t end_pos = FindParenMatch(symbol_end);
      if (end_pos == npos) {
        emp::notify::Exception("emp::string_utils::replace_vars::missing_close",
                               "No close brace found in string_utils::replace_vars()",
                               *this);
        break;
      }

      String key          = GetRange(symbol_end + 1, end_pos);
      auto replacement_it = var_map.find(key);
      if (replacement_it == var_map.end()) {
        emp::notify::Exception("emp::string_utils::replace_vars::missing_var",
                               Make("Lookup variable not found in var_map (key=", key, ")"),
                               key);
        break;
      }
      ReplaceRange(pos, end_pos + 1, replacement_it->second);  // Put into place.
      pos = Find(symbol, pos + replacement_it->second.size(), syntax);
    }

    return *this;
  }

  /// @brief Find any instance of MACRO_NAME(ARGS) and replace it with fun(ARGS).
  /// @param start_str Initial sequence of macro to look for; for example "REPLACE("
  /// @param end_str   Sequence that ends the macro; for example ")"
  /// @param macro_fun Function to call with contents of macro.  Params are macro_args (string), line_num (size_t), and hit_num (size_t)
  /// @param syntax What values should we skip as quotes or parens?
  /// @return This string object, post processing.
  /// @todo Separate syntax into find_start syntax and find_end (inside macro) syntax.
  template <typename FUN_T>
  String & String::ReplaceMacro(const String & start_str,
                                const String & end_str,
                                const FUN_T & macro_fun,
                                const String::Syntax & syntax) {
    if (start_str.empty() || end_str.empty()) { return *this; }
    // We need to identify the comparator and divide up arguments in macro.
    size_t macro_count = 0;  // Count of the number of hits for this macro.
    size_t line_num    = 0;  // Line number where current macro hit was found.
    size_t prev_pos    = 0;
    for (size_t macro_pos = Find(start_str, 0, syntax); macro_pos != npos;
         macro_pos        = Find(start_str, macro_pos + 1, syntax)) {
      // Make sure we're not just extending a previous identifier.
      if (macro_pos && is_idchar(Get(macro_pos - 1))) { continue; }

      line_num += Count('\n', prev_pos, macro_pos);  // Count lines leading up to this macro.

      // Isolate this macro instance and call the conversion function.
      const size_t end_pos    = Find(end_str, macro_pos + start_str.size(), syntax);
      if (end_pos == npos) { break; }
      const String macro_body = GetRange(macro_pos + start_str.size(), end_pos);

      String new_str = macro_fun(macro_body, line_num, macro_count);
      ReplaceRange(macro_pos, end_pos + end_str.size(), new_str);
      prev_pos = macro_pos;
      macro_count++;
    }

    return *this;
  }

  /// Test if an input string is properly formatted as a literal character.
  bool String::IsLiteralChar() const {
    // Must contain a representation of a character, surrounded by single quotes.
    if (size() < 3 || size() > 6) { return false; }
    if (Get(0) != '\'' || back() != '\'') { return false; }

    // If there's only a single character in the quotes, it's USUALLY legal.
    if (size() == 3) { return Get(1) != '\'' && Get(1) != '\\'; }

    // Multiple chars must begin with a backslash.
    if (Get(1) != '\\') { return false; }

    const size_t escape_size = size() - 3;
    const bool is_octal      = Get(2) >= '0' && Get(2) <= '7';
    if (!is_octal) { return escape_size == 1 && is_escape_code(Get(2)); }
    for (size_t pos = 2; pos < size() - 1; ++pos) {
      if (Get(pos) < '0' || Get(pos) > '7') { return false; }
    }
    return escape_size <= 3;
  }

  /// Test if an input string is properly formatted as a literal string.
  bool String::IsLiteralString(CharSet quote_marks) const {
    // Must begin and end with proper quote marks.
    if (size() < 2 || !quote_marks.Has(Get(0)) || back() != Get(0)) { return false; }

    // Are all of the characters valid?
    for (size_t pos = 1; pos < size() - 1; pos++) {
      if (Get(pos) == Get(0)) {
        return false;  // Cannot have a raw quote in the middle.
      }
      if (Get(pos) == '\\') {  // Allow escaped characters...
        if (pos == size() - 2) {
          return false;  // Backslash must have char to escape.
        }
        pos++;  // Skip past escaped character.
        if (Get(pos) >= '0' && Get(pos) <= '7') {
          for (size_t count = 1; count < 3 && pos + 1 < size() - 1 && Get(pos + 1) >= '0'
               && Get(pos + 1) <= '7'; ++count) {
            ++pos;
          }
        } else if (!is_escape_code(Get(pos))) {
          return false;  // Illegal escaped character.
        }
      }
    }

    // @CAO: Need to check special types of numerical escapes (e.g., ascii codes!)

    return true;  // No issues found; mark as correct.
  }

  /// Test if an input string is properly formatted as a literal string.
  String String::DiagnoseLiteralString(CharSet quote_marks) const {
    // A literal string must begin and end with a double quote and contain only valid characters.
    if (size() < 2) { return "Too short!"; }
    if (!quote_marks.Has(Get(0))) { return "Must begin and end in quotes."; }
    if (back() != Get(0)) { return "Must have begin and end quotes that match."; }

    // Are all of the characters valid?
    for (size_t pos = 1; pos < size() - 1; pos++) {
      if (Get(pos) == Get(0)) { return "Has a floating quote."; }
      if (Get(pos) == '\\') {
        if (pos == size() - 2) {
          return "Cannot escape the final quote.";  // Backslash must have char to escape.
        }
        pos++;
        if (Get(pos) >= '0' && Get(pos) <= '7') {
          for (size_t count = 1; count < 3 && pos + 1 < size() - 1 && Get(pos + 1) >= '0'
               && Get(pos + 1) <= '7'; ++count) {
            ++pos;
          }
        } else if (!is_escape_code(Get(pos))) {
          return "Unknown escape character.";
        }
      }
    }

    // @CAO: Need to check special types of numerical escapes (e.g., ascii codes!)

    return "Good!";
  }

  // -------------------------------------------------------------
  //
  // ------------- Stand-alone function definitions --------------
  //
  // -------------------------------------------------------------


  template <typename... Ts>
  String MakeString(Ts &&... args) {
    return String::Make(std::forward<Ts>(args)...);
  }

  /// @brief Convert a character into a escape sequence, if needed.
  /// @param c Character to convert
  /// @param include_visible Should we convert visible character that are often escaped (like " or \)
  /// @return A string representing the escaped character
  String MakeEscaped(char c, bool include_visible) {
    switch (c) {
      case '\0':   return "\\0";
      case '\001': return "\\001";
      case '\002': return "\\002";
      case '\003': return "\\003";
      case '\004': return "\\004";
      case '\005': return "\\005";
      case '\006': return "\\006";
      case '\a':   return "\\a";    // case  7 (audible bell)
      case '\b':   return "\\b";    // case  8 (backspace)
      case '\t':   return "\\t";    // case  9 (tab)
      case '\n':   return "\\n";    // case 10 (newline)
      case '\v':   return "\\v";    // case 11 (vertical tab)
      case '\f':   return "\\f";    // case 12 (form feed - new page)
      case '\r':   return "\\r";    // case 13 (carriage return)
      case '\016': return "\\016";  // case 14
      case '\017': return "\\017";  // case 15
      case '\020': return "\\020";  // case 16
      case '\021': return "\\021";  // case 17
      case '\022': return "\\022";  // case 18
      case '\023': return "\\023";  // case 19
      case '\024': return "\\024";  // case 20
      case '\025': return "\\025";  // case 21
      case '\026': return "\\026";  // case 22
      case '\027': return "\\027";  // case 23
      case '\030': return "\\030";  // case 24
      case '\031': return "\\031";  // case 25
      case '\032': return "\\032";  // case 26
      case '\033': return "\\033";  // case 27 (ESC), sometimes \e
      case '\034': return "\\034";  // case 28
      case '\035': return "\\035";  // case 29
      case '\036': return "\\036";  // case 30
      case '\037': return "\\037";  // case 31

      case '\"':   return include_visible ? "\\\"" : "\"";  // case 34
      case '\'':   return include_visible ? "\\\'" : "\'";  // case 39
      case '\\':   return include_visible ? "\\\\" : "\\";  // case 92
      case '\177': return "\\177";                          // case 127 (delete)
      default:     return emp::MakeString(c);
    }
  }

  /// @brief Convert chars in a string into escape sequences, as needed.
  /// @param in String to convert
  /// @param inc_visible Should we convert visible character that are often escaped (like " or \)
  /// @return A string representing the escaped sequence of chars
  String MakeEscaped(const String & in, bool include_visible) {
    String out;
    out.reserve(in.size());
    for (char c : in) { out += MakeEscaped(c, include_visible); }
    return out;
  }

  String MakeCSVSafe(const String & in) {
    const bool needsEscape = in.find_first_of(",\"\n\r") != String::npos;
    if (!needsEscape) { return in; }

    String out;
    out.reserve(in.size() + 2 + static_cast<size_t>(std::count(in.begin(), in.end(), '"')));

    out.push_back('\"');
    for (const char c : in) {
      if (c == '\"') {
        out.push_back('\"');  // CSV quotes are escaped by doubling them.
      }
      out.push_back(c);
    }
    out.push_back('\"');

    return out;
  }

  /// Take a string and replace reserved HTML characters with character entities
  String MakeWebSafe(const String & in, bool convert_space) {
    String out;
    out.reserve(in.size());
    for (const char c : in) {
      switch (c) {
        case '&':  out += "&amp;"; break;
        case '<':  out += "&lt;"; break;
        case '>':  out += "&gt;"; break;
        case '\'': out += "&apos;"; break;
        case '"':  out += "&quot;"; break;
        case ' ':  out += convert_space ? "&nbsp;" : " "; break;
        case '\n': out += convert_space ? "<br>" : "\n"; break;
        default:   out += c;
      }
    }
    return out;
  }

  /// Take a char and convert it to a C++-style literal.
  [[nodiscard]] String MakeLiteral(char value) {
    return std::format("'{}'", MakeEscaped(value).str());
  }

  /// Take a string or iterable and convert it to a C++-style literal.
  /// This is the version for string. The version for an iterable is below.
  [[nodiscard]] String MakeLiteral(const std::string & value) {
    // Add quotes to the ends and convert each character.
    std::stringstream ss;
    ss << "\"";
    for (const char c : value) { ss << MakeEscaped(c); }
    ss << "\"";
    return ss.str();
  }

#ifndef DOXYGEN_SHOULD_SKIP_THIS

  /// Take a value and convert it to a C++-style literal.
  template <typename T>
  [[nodiscard]] String MakeLiteral(const T & value) {
    if constexpr (std::is_convertible_v<T, std::string>) { return MakeLiteral(std::string{value}); }

    std::stringstream ss;
    if constexpr (emp::IsIterable<T>::value) {
      ss << "{ ";
      for (auto it = std::begin(value); it != std::end(value); ++it) {
        if (it != std::begin(value)) { ss << ","; }
        ss << MakeLiteral(*it);
      }
      ss << " }";
    } else if constexpr (std::is_arithmetic_v<T>) {
      return std::format("{}", value);
    } else {
      ss << value;
    }
    return ss.str();
  }

#endif  // #ifndef DOXYGEN_SHOULD_SKIP_THIS

  /// Convert a literal character representation to an actual string.
  /// (i.e., 'A', ';', or '\n')
  [[nodiscard]] char MakeCharFromLiteral(const String & value) {
    const bool is_literal = value.IsLiteralChar();
    if (!is_literal) { return '\0'; }
    // Given the assert, we can assume the string DOES contain a literal representation,
    // and we just need to convert it.

    if (value.size() == 3) { return value[1]; }
    if (value[2] < '0' || value[2] > '7') { return emp::ToEscapeChar(value[2]); }

    unsigned char out = 0;
    for (size_t pos = 2; pos < value.size() - 1; ++pos) {
      out = static_cast<unsigned char>(out * 8 + static_cast<unsigned char>(value[pos] - '0'));
    }
    return static_cast<char>(out);
  }

  /// Convert a literal string representation to an actual string.
  [[nodiscard]] String MakeStringFromLiteral(const String & value,
                                             [[maybe_unused]] CharSet quotes) {
    if (!value.IsLiteralString(quotes)) { return ""; }
    // Given the assert, we can assume string DOES contain a literal string representation.

    String out_string;
    out_string.reserve(value.size() - 2);  // Make a guess on final size.

    for (size_t pos = 1; pos < value.size() - 1; pos++) {
      // If we don't have an escaped character, just move it over.
      if (value[pos] != '\\') {
        out_string.push_back(value[pos]);
      } else {
        ++pos;
        if (value[pos] < '0' || value[pos] > '7') {
          out_string.push_back(emp::ToEscapeChar(value[pos]));
          continue;
        }

        unsigned char out = 0;
        for (size_t count = 0; count < 3 && pos < value.size() - 1 && value[pos] >= '0'
             && value[pos] <= '7'; ++count, ++pos) {
          out = static_cast<unsigned char>(out * 8 + static_cast<unsigned char>(value[pos] - '0'));
        }
        --pos;
        out_string.push_back(static_cast<char>(out));
      }
    }

    return out_string;
  }

  template <typename T>
  [[nodiscard]] T MakeFromLiteral(const String & value) {
    if (value.empty()) { return T{}; }

    if constexpr (std::is_same_v<char, T>) {
      return MakeCharFromLiteral(value);
    } else if constexpr (std::is_base_of_v<std::string, T>) {
      return MakeStringFromLiteral(value);
    } else if constexpr (std::is_floating_point_v<T>) {
      return static_cast<T>(std::stold(value));
    } else if constexpr (std::is_unsigned_v<T>) {
      return static_cast<T>(std::stoull(value));
    } else if constexpr (std::is_signed_v<T>) {
      return static_cast<T>(std::stoll(value));
    } else {
      static_assert(emp::dependent_false<T>(), "Invalid conversion for MakeFromLiteral()");
      return T{};
    }
  }

  /// Convert a string to all uppercase.
  [[nodiscard]] String MakeUpper(const String & value) {
    String out = value;
    for (char & c : out) {
      c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return out;
  }

  /// Convert a string to all lowercase.
  [[nodiscard]] String MakeLower(const String & value) {
    String out = value;
    for (char & c : out) {
      c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
  }

  /// Make first letter of each word upper case
  [[nodiscard]] String MakeTitleCase(String value) {
    constexpr char char_shift = 'a' - 'A';
    bool next_upper           = true;

    for (char & ch : value) {
      if (next_upper && ch >= 'a' && ch <= 'z') {
        ch -= char_shift;
      } else if (!next_upper && ch >= 'A' && ch <= 'Z') {
        ch += char_shift;
      }
      next_upper = (ch == ' ');
    }

    return value;
  }

  // Convert letters in this string from PascalCase to ALL_CAPS
  [[nodiscard]] inline String PascalToCaps(String value) {
    bool last_lower = false;
    for (size_t i = 0; i < value.size(); ++i) {
      char & ch = value[i];
      if (is_lower_letter(ch)) {
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        last_lower = true;
      } else if (is_upper_letter(ch)) {
        if (last_lower) {
          value.insert(i, "_");
          ++i;
        }
        last_lower = false;
      } else {
        last_lower = false;
      }  // Something else...
    }
    return value;
  }

  /// Make a string with the correct pluralization of the item being counted.  For example,
  /// MakeCount(1, "cow") would produce "1 cow", but MakeCount(2, "cow") would produce "2 cows".
  [[nodiscard]] String MakeCount(int val, const String & item, const String & plural_suffix) {
    if (val == 1 || val == -1) { return MakeString(val, ' ', item); }
    return MakeString(val, " ", item, plural_suffix);
  }

  [[nodiscard]] String MakeCount(int val, const String & item) {
    return MakeCount(val, item, "s");
  }

  /// Convert a unsigned integer into its hexadecimal equivalent.
  [[nodiscard]] String MakeHexString(std::unsigned_integral auto  value, size_t min_width) {
    constexpr char hex_lookup[] = "0123456789ABCDEF";
    if (value == 0) return emp::String(min_width, '0');

    String result;
    while (value > 0) {
      result.Prepend(hex_lookup[value % 16]);
      value /= 16;
    }
    return result.PadFront('0', min_width);
  }

  /// Allow hex strings to be generated from signed values as well.
  [[nodiscard]] String MakeHexString(std::signed_integral auto  value, size_t min_width) {
    using value_t    = decltype(value);
    using unsigned_t = std::make_unsigned_t<value_t>;
    const unsigned_t unsigned_value = static_cast<unsigned_t>(value);
    if (value < 0) { return "-" + MakeHexString(unsigned_t{0} - unsigned_value, min_width); }
    return MakeHexString(unsigned_value, min_width);
  }

  /// Convert an integer to a roman numeral string.
  [[nodiscard]] String MakeRoman(int val) {
    constexpr int VALUE_MAX = 3999;  // Max value with traditional Roman numerals
    constexpr int GROUPING  = 1000;  // How to group for oversize values
    constexpr int VALUE_M   = 1000;
    constexpr int VALUE_D   = 500;
    constexpr int VALUE_C   = 100;
    constexpr int VALUE_L   = 50;
    constexpr int VALUE_X   = 10;
    constexpr int VALUE_V   = 5;

    if (val == std::numeric_limits<int>::min()) { return ""; }

    String out;
    if (val < 0) {
      out += "-";
      val *= -1;
    }

    // If out of bounds, divide up into sections of 1000 each.
    if (val > VALUE_MAX) {
      out += MakeRoman(val / GROUPING);
      val %= GROUPING;
      out += '|';
    }

    // Loop through dealing with the rest of the number.
    while (val > 0) {
      if (val >= VALUE_M) {
        out += "M";
        val -= VALUE_M;
      } else if (val >= (VALUE_M - VALUE_C)) {
        out += "CM";
        val -= (VALUE_M - VALUE_C);
      } else if (val >= VALUE_D) {
        out += "D";
        val -= VALUE_D;
      } else if (val >= (VALUE_D - VALUE_C)) {
        out += "CD";
        val -= (VALUE_D - VALUE_C);
      } else if (val >= VALUE_C) {
        out += "C";
        val -= VALUE_C;
      } else if (val >= (VALUE_C - VALUE_X)) {
        out += "XC";
        val -= (VALUE_C - VALUE_X);
      } else if (val >= VALUE_L) {
        out += "L";
        val -= VALUE_L;
      } else if (val >= (VALUE_L - VALUE_X)) {
        out += "XL";
        val -= (VALUE_L - VALUE_X);
      } else if (val >= VALUE_X) {
        out += "X";
        val -= VALUE_X;
      } else if (val == (VALUE_X - 1)) {
        out += "IX";
        val -= (VALUE_X - 1);
      } else if (val >= VALUE_V) {
        out += "V";
        val -= VALUE_V;
      } else if (val == (VALUE_V - 1)) {
        out += "IV";
        val -= (VALUE_V - 1);
      } else {
        out += "I";
        val -= 1;
      }
    }

    return out;
  }

  template <typename CONTAINER_T>
  String MakeList(const CONTAINER_T & container, std::string separator) {
    if (container.size() == 0) { return ""; }

    // Print the first element in the list.
    auto it    = container.begin();
    String out = MakeString(*it);
    ++it;

    // Print any additional elements with separator in between.
    while (it != container.end()) {
      out.Append(separator, *it);
      ++it;
    }

    return out;
  }

  template <typename... ARG_Ts>
  [[nodiscard]] inline String MakeArgList(ARG_Ts &&... args) {
    if constexpr (sizeof...(args) == 0) {
      return "";
    } else {
      emp::String out;
      bool first = true;
      ((out.Append((first ? "" : ","), std::forward<ARG_Ts>(args)), first = false), ...);
      return out;
    }
  }

  template <typename CONTAINER_T, typename TRANSFORM_FUN_T>
  String MakeEnglishList(const CONTAINER_T & container, TRANSFORM_FUN_T fun) {
    if (container.size() == 0) { return ""; }
    if (container.size() == 1) { return MakeString(fun(*container.begin())); }

    auto back_it = container.end();
    back_it--;
    if (container.size() == 2) {
      return MakeString(fun(*container.begin()), " and ", fun(*back_it));
    }

    auto it    = container.begin();
    String out = MakeString(fun(*it));
    for (++it; it != back_it; ++it) { out += MakeString(", ", fun(*it)); }
    out += MakeString(", and ", fun(*back_it));

    return out;
  }

  /// Create a standard English list from a container of strings.
  /// For example, the strings {"one", "two"} would become "one and two"
  //  The strings {"one", "two", "three"} would become "one, two, and three"
  template <typename CONTAINER_T>
  String MakeEnglishList(const CONTAINER_T & container) {
    return MakeEnglishList(
      container,
      [](const typename CONTAINER_T::value_type & x) -> const typename CONTAINER_T::value_type & {
        return x;
      });
  }

  template <typename CONTAINER_T>
  String MakeQuotedList(const CONTAINER_T & container) {
    return MakeEnglishList(container, [](const typename CONTAINER_T::value_type & x) {
      return MakeLiteral(x);
    });
  }

  template <typename... Args>
  String MakeFormatted(const std::format_string<Args...> & format, Args &&... args) {
    return std::format(std::move(format), std::forward<Args>(args)...);
  }

  /// Concatenate n copies of a string.
  String MakeRepeat(const String & base, size_t n) {
    String out;
    emp_assert(base.empty() || n <= out.max_size() / base.size(), base.size(), n);
    out.reserve(n * base.size());
    for (size_t i = 0; i < n; ++i) { out += base; }
    return out;
  }

  String MakeTrimFront(const String & in, const CharSet & chars) {
    return in.substr(chars.CountFrontMatches(in));
  }

  String MakeTrimBack(const String & in, const CharSet & chars) {
    return in.substr(0, in.size() - chars.CountBackMatches(in));
  }

  /// Remove chars from the beginning AND end of a string.
  String MakeTrimmed(String in, const CharSet & chars) {
    return in.TrimFront(chars).TrimBack(chars);
  }

  // Take a set of characters and compress sequences of them down to a single character.
  String MakeCompressed(String in,
                        const CharSet & compress_chars,
                        char compress_to,
                        bool trim_start,
                        bool trim_end) {
    bool skip_next = trim_start;  // Remove characters from beginning of line?
    size_t pos     = 0;
    for (const auto c : in) {
      if (compress_chars.Has(c)) {  // This char should be compressed.
        if (skip_next) {
          continue;  // Already skipping...
        }
        in.Get(pos++) = compress_to;  // Convert any block of chars to a single replace char.
        skip_next     = true;
      } else {  // Not a char to compress.
        in.Get(pos++) = c;
        skip_next     = false;
      }
    }

    if (trim_end && (pos != 0) && skip_next) {
      pos--;  // Remove char from end if needed.
    }
    in.resize(pos);

    return in;
  }

  /// Remove all characters not specified in CharSet.
  String MakeFiltered(String in, const CharSet & chars) {
    size_t cur_pos = 0;
    for (const auto c : in) {
      if (chars.Has(c)) { in.Get(cur_pos++) = c; }
    }
    in.resize(cur_pos);
    return in;
  }

  /// Remove all instances of specified characters from file.
  String MakeRemoveChars(String in, const CharSet & chars) {
    size_t cur_pos = 0;
    for (const auto c : in) {
      if (!chars.Has(c)) { in.Get(cur_pos++) = c; }
    }
    in.resize(cur_pos);
    return in;
  }

  /// Make a string safe(r)
  String MakeSlugify(String in) {
    in.SetLower().RemovePunctuation().Compress().ReplaceAll(' ', '-');
    return in;
  }

  /// This function returns values from a container as a single string separated
  /// by a given delimiter and with optional surrounding strings.
  /// @param container is any standard-interface container holding objects to be joined.
  /// @param join_str optional delimiter
  /// @param open string to place before each string (e.g., "[" or "'")
  /// @param close string to place after each string (e.g., "]" or "'")
  /// @return merged string of all values
  template <typename CONTAINER_T>
  String Join(const CONTAINER_T & container,
              const std::string & join_str,
              const std::string & open,
              const std::string & close) {
    if (container.size() == 0) { return ""; }
    if (container.size() == 1) { return MakeString(open, container.front(), close); }

    std::stringstream out;
    for (auto it = container.begin(); it != container.end(); ++it) {
      if (it != container.begin()) { out << join_str; }
      out << open << MakeString(*it) << close;
    }

    return out.str();
  }

}  // namespace emp

template <>
struct std::hash<emp::String> {
  size_t operator()(const emp::String & str) const noexcept { return str.Hash(); }
};

// Allow emp::String to be used directly with std::format / std::print.
// Without this, the range-of-char formatter would be used, printing ['h','e','l','l','o'].
template <typename CHAR_T>
struct std::formatter<emp::String, CHAR_T> : std::formatter<std::string, CHAR_T> {};

#endif  // #ifndef INCLUDE_EMP_TOOLS_STRING_HPP_GUARD

// Local settings for Empecable file checker.
// empecable_words: nrt apos quot
