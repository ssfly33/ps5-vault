PS5 title-name data
===================
`ps5_titles.tsv` is derived from https://github.com/andshrew/PlayStation-Titles
(`Json/PS5_Titles.json`, MIT License, Copyright (c) 2022 andshrew). Each line is:

    PPSA12345<TAB>Game name

Snapshot date: 2026-12-27. The full license text is in `LICENSE` next to this file.
The file is embedded into PS5 Vault through `coreorbis/orbis-shims/titledb.S`.
It is only a fallback for games whose metadata (titleName) is no longer on the console.
