# Font sources (not included, they are large)

`tools/make_fonts.py` needs these files in this folder:

| File | From |
|---|---|
| `IBMPlexSansKR-Medium.ttf`, `IBMPlexSansKR-SemiBold.ttf` | https://github.com/google/fonts/tree/main/ofl/ibmplexsanskr |
| `SpaceGrotesk[wght].ttf` | https://github.com/google/fonts/tree/main/ofl/spacegrotesk |
| `MaterialSymbolsRounded.ttf` (the variable font, renamed) | https://github.com/google/material-design-icons/tree/master/variablefont |

The generated fonts in `src/fonts/` are already in the project; run the script only after changing
the texts in `src/ui_strings.h` or the icon list.
