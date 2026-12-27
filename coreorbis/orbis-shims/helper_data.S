// PS5 Vault: the helper-only ELF (build/ps5/PS5Vault-helper.elf) embedded in the installer.
// The installer writes it to the PLDMGR local-payload slot so it starts automatically after a reboot.
//
// SPDX-License-Identifier: GPL-3.0-or-later

.section .rodata
.balign 16
.global vault_helper_elf_begin
vault_helper_elf_begin:
.incbin "build/ps5/PS5Vault-helper.elf"
.global vault_helper_elf_end
vault_helper_elf_end:
.previous

.section .note.GNU-stack,"",@progbits
