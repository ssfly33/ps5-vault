// PS5 Vault: the web shortcut tile built into PS5Vault.elf (ProsperoInstall.h).
//
// A Media-page web tile only needs sce_sys/param.json and sce_sys/icon0.png. The browser page itself is served by
// the helper at http://127.0.0.1:8090/, so there is no eboot.bin, native runtime or home-screen art to embed.
// Only the installer/helper ELF links this file.
//
// SPDX-License-Identifier: MIT

#include "ProsperoInstall.h"

#define GENPLUS_INCBIN(sym, path)                                                                                  \
	__asm__(".section .rodata\n"                                                                               \
			".balign 16\n"                                                                                     \
			".global " #sym "_begin\n" #sym "_begin:\n"                                                        \
			".incbin \"" path "\"\n"                                                                           \
			".global " #sym "_end\n" #sym "_end:\n"                                                            \
			".previous\n");                                                                                    \
	extern "C" const unsigned char sym##_begin[];                                                              \
	extern "C" const unsigned char sym##_end[];

GENPLUS_INCBIN(genplus_app_param, APP_PARAM)
GENPLUS_INCBIN(genplus_app_icon0, APP_ICON0)

const EmbeddedAppFile* EmbeddedAppFiles()
{
	static const EmbeddedAppFile files[] = {
		{"sce_sys/icon0.png", genplus_app_icon0_begin, genplus_app_icon0_end},
		{"sce_sys/param.json", genplus_app_param_begin, genplus_app_param_end},
		{nullptr, nullptr, nullptr},
	};
	return files;
}
