# Newton OS functions (NewtNOS.c)

`src/newt_core/NewtNOS.c` adds about 150 global functions from the Newton OS
2.1 API that NEWT/0 lacked. They keep that API's names, arguments and results.

- **Numbers:** Floor, Ceiling, Round, Trunc, Real, Abs, Signum, Max, Min,
  Random, BXor, Ticks, and the C maths functions (Sqrt, Sin, Pow, Atan2, Fmod,
  Rint, IsNaN and the rest).
- **Binary objects:** the Extract and Stuff functions for Byte, Word, Long,
  XLong, Char, UniChar, Bytes, CString and PString, plus BinEqual and
  BinaryMunger. Characters are converted to and from Mac Roman.
- **Strings:**
  - editing: StrMunger, Upcase, Downcase, Capitalize(Words), TrimString,
    StripDiacriticals, StrReverse, SubstituteChars, StrConcat;
  - searching and comparing: StrCompare, StrPosExact, CharPos, StrTokenize;
  - numbers: StringToNumber, NumberStr;
  - characters and symbols: the Is… character tests, SymbolName, MakeSymbol,
    GetFunctionArgCount.
- **Arrays and sets:** ArrayInsert, ArrayRemoveCount, ArrayMunger, ArrayPos,
  LSearch, Sort (also StableSort, InsertionSort, ShellSort, QuickSort),
  SetAdd, SetRemove, SetUnion, SetDifference, SetOverlaps, Map.
- **Dates:** Date and TotalMinutes, in minutes since 1 January 1904.

The maths, binary, character and string functions are C. The array, set,
sorting and date functions are NewtonScript, held in NewtNOS.c and compiled
once, the first time the VM starts.

## Testing

`probe.newt` calls the functions 273 ways and prints `label => value`.
`expected.out` holds the expected answers. Some cases check the interpreter
itself: paths, foreach, closures, exceptions, literals and NSOF.

    newt64 tests/nos/probe.newt > out.txt
    python3 tests/nos/compare.py out.txt

## Behaviour worth knowing

- **Numbers:**
  - `Floor` and `Ceiling` return integers. A result outside 30 bits stays a
    real, as Newton integers are 30 bits.
  - `Round` and `Trunc` return reals.
  - `Max` and `Min` return one of their arguments unchanged. They take two
    numbers or two strings; anything else throws error -48210.
  - `StringToNumber` always returns a real. It accepts `" 12"`, `"-7"`,
    `".5"`, `"1,000"`, `"$ 4"` and `"(4)"` (-4), and stops at a space, `%`
    or the closing `)`, so `"4 x"` is 4. It rejects `"+3"`, `"1e3"`,
    `"4,3"` and `"12abc"`.
  - `NumberStr` groups thousands and gives 15 significant digits.
- **Strings:**
  - `StrCompare` and the `'|str<|` test ignore case and accents.
  - `Upcase`, `Downcase`, `Capitalize`, `CapitalizeWords`, `TrimString`,
    `StrMunger`, `StrReverse` and `StripDiacriticals` change their argument
    in place; `SubstituteChars` returns a copy. `Upcase` and `Downcase` also
    take a character and return it in the other case.
- **Arrays and sets:**
  - `ArrayRemoveCount` returns nil.
  - `SetDifference` returns a copy without the first occurrence of each item.
  - `SetOverlaps` returns the index in its first argument.
  - `Map` calls its function for each slot and returns nil.
  - `LSearch` takes the same tests as `Sort`, and `'|str=|`; a test
    function is called with the item and the key, and matches when it
    returns 0 or another true value.
  - Without a test, `ArrayPos` compares with `=`, so two equal strings are
    different items.
  - `Sort` is stable and sorts in place. Its tests are `'|<|`, `'|>|`,
    `'|str<|`, `'|str>|`, `'|sym<|`, `'|sym>|`, `'|chr<|`, `'|chr>|` or a
    function; its key is nil, a slot, a path or a function.
  - `SubstituteChars` repeats its replacements when there are fewer of
    them than characters to replace.

## Limitations

- **Strings are kept as UTF-8 and indexed in UTF-16 code units.** StrLen,
  `s[i]`, SubStr, StrPos, CharPos, StrMunger and StrExactCompare count
  UTF-16 code units, as Newton OS does: a character beyond U+FFFF is two.
  Length, the Extract and Stuff functions, BinaryMunger, SetLength,
  MakeBinary and SetClass see a string's bytes as Newton OS keeps them
  (UTF-16BE and a two-byte terminator), so `Length("abc")` is 8. NEWT/0
  translates at each call; a null character inside a string is kept as the
  bytes C0 80. Case conversion and accent stripping cover ASCII and
  Latin-1. The character tests (IsAlpha and the others) are ASCII only.
- **Object errors** from most functions are thrown as
  `evt.ex.fr;type.ref.frame` with a data frame, not as `evt.ex.fr` with an
  `error` slot. The binary functions (the Extract and Stuff functions,
  BinaryMunger) throw as Newton OS does: ExtractLong of a value outside 30
  bits is `evt.ex.fr` with error -48207, and a bad argument or range
  -48210. `Max` and `Min` throw the same way, and an integer `div` or
  `mod` by zero throws `evt.ex.div0` with error -50000.
- **Date and TotalMinutes** use the Gregorian calendar and take no account
  of time zones.
- **Not included:** functions that need a host, such as deferred and delayed
  calls, user configuration, stores and soups, views and communications.
  TimeInSeconds is not included either.
