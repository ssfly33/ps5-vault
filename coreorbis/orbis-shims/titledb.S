// PS5 Vault: the embedded PS5 title-name database (deps/titledb/ps5_titles.tsv).
// Built from the andshrew/PlayStation-Titles snapshot; see deps/titledb/README.md.
//
// SPDX-License-Identifier: GPL-3.0-or-later

.section .rodata
.balign 16
.global ps5_titledb_begin
ps5_titledb_begin:
.incbin "deps/titledb/ps5_titles.tsv"
.global ps5_titledb_end
ps5_titledb_end:
.previous

.section .note.GNU-stack,"",@progbits
