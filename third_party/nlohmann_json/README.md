# JSON dependency

Vendored unmodified JSON for Modern C++ **v3.12.0** header, MIT licensed (see LICENSE.MIT).
Only the upstream license's trailing space on its first line is removed; legal text is unchanged.
The PC and ESP32 builds use this header for configuration decoding and transport JSON. The portable allocation core and request generator do not depend on it.

- Header source: https://raw.githubusercontent.com/nlohmann/json/v3.12.0/single_include/nlohmann/json.hpp
- License source: https://raw.githubusercontent.com/nlohmann/json/v3.12.0/LICENSE.MIT
- No network access is needed at configure/build time.
- SAX numeric lexemes preserve seeds before any application numeric conversion.
- Parser numeric magnitude/resource limitations are reported explicitly; they do not redefine the class contract.
- SHA-256 json.hpp: `AAF127C04CB31C406E5B04A63F1AE89369FCCDE6D8FA7CDDA1ED4F32DFC5DE63`
- Upstream license SHA-256 before whitespace normalization: `46A65CFFD1EA955132D95A8DD921640714A8D6B537D2E4E482D31145AE95B603`
