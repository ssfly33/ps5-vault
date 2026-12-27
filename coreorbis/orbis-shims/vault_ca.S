// PS5 Vault: the Mozilla CA bundle (vault_ca.pem) linked into the helper payload.
// The helper writes it to <OrbisRoot>/ca.pem on startup and libcurl verifies OpenList's HTTPS certificate
// against it.  This mirrors how the helper embeds its ELF payloads (helper_data.cpp).
//
// SPDX-License-Identifier: GPL-3.0-or-later

.section .rodata
.balign 16
.global vault_ca_begin
vault_ca_begin:
.incbin "coreorbis/orbis-shims/vault_ca.pem"
.global vault_ca_end
vault_ca_end:
.previous
