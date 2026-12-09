# numkit/str

[![License: 0BSD](https://img.shields.io/badge/License-0BSD-blue.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.wikipedia.org/wiki/C%2B%2B20)

String manipulation, text formatting, radix/IEEE-754 conversions, and regular expression module for **[NumKit](https://github.com/numkit/numkit)**, powered by [`keel::regex`](https://github.com/keelcpp/regex).

---

## SAST Tools

[![PVS-Studio](https://img.shields.io/badge/PVS--Studio-SAST%20Verified-01a8e5?style=for-the-badge)](https://pvs-studio.com/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source)

[PVS-Studio](https://pvs-studio.com/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source) - static code analyzer for Enterprise (C, C++, C#, Go, and Java) and Web (JS and TS) development.

---

## Features

- **Comparisons & Predicates (`include/numkit/str.hpp`)**: `strcmp`, `strcmpi`, `strncmp`, `strncmpi`, `strmatch`, `matches`, `contains`, `startsWith`, `endsWith`, `isletter`, `isspace`, `isstrprop`, `isstringscalar` / `isStringScalar`, `validatestring`.
- **Joining, Splitting & Construction**: `strcat`, `append`, `strjoin`, `join`, `strsplit`, `split`, `splitlines`, `strtok`, `blanks`, `newline`, `strings`.
- **Editing, Searching & Extraction**: `upper`, `lower`, `strtrim`, `deblank`, `strip`, `pad`, `strjust`, `reverse`, `strlength`, `count`, `strfind`, `findstr`, `strrep`, `replace`, `erase`, `extract`, `extractAfter`, `extractBefore`, `extractBetween`, `insertAfter`, `insertBefore`, `eraseBetween`, `replaceBetween`.
- **Formatting & Base Conversions**: `num2str`, `int2str`, `mat2str`, `str2double`, `compose`, `convertCharsToStrings`, `convertStringsToChars`, `convertContainedStringsToChars`, `dec2bin`, `dec2hex`, `dec2base`, `base2dec`, `bin2dec`, `hex2dec`, `hex2num`, `num2hex`.
- **Regular Expressions**: `regexp`, `regexpi`, `regexprep`, and `regexptranslate` backed by `keel::regex`.

---

## Building & Testing

CMake target: `numkit_str` (alias `numkit::str`), test binary: `numkit_str_test` (`tests/cpp_api_test.cpp`).

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

---

## License

This software is released under the **[BSD Zero Clause License (0BSD)](LICENSE)**.
