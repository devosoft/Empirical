# Config


## Inspecting settings without execution

`SettingsManager::ParseConfiguration(text)` returns ordered `SettingsStatement`
records or source-located syntax diagnostics. Assignments contain fully scoped
names; directives retain their original argument lexemes for caller validation.
No setting setters or keyword callbacks run. The ordinary loader and standalone
`SettingsParser` share token definitions and syntax validation. Typed value and
metadata checks remain available through `ParseSettingValue(s)` and
`TryApplySettingValues`; successful setter side effects are not rolled back.

`SnapshotSettings(predicate)` returns current registered setting values as a map;
the optional predicate can omit local settings. `TryDecodeCommandArgument` returns
a decoded quoted literal or an unchanged unquoted argument. Its convenience
`DecodeCommandArgument` reports malformed literals through `notify::Error`.
Keyword callbacks continue to receive raw tokens, preserving nested commands.

`String::TryAs<T>()` returns a numeric value or an error string. Options select
surrounding whitespace and finite-only floating-point results. Arithmetic parsing
requires complete input consumption. `As<T>(fallback)` retains its fallback API.
