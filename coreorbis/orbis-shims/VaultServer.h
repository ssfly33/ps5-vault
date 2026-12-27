// PS5 Vault: the helper's gallery, save manager and WebDAV / Telegram backup service.
//
// The helper calls StartServer() once.  The phone page is served on the LAN (port 8090 by default); a small status
// line for the TV app is served on 127.0.0.1:9095.  The server keeps running while the helper runs, independently
// of whether the TV app is open.
//
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace captures
{
// The phone page.
constexpr int kWebPort = 8090;
// The TV app's status line.
constexpr int kControlPort = 9095;

// Starts the HTTP server, the control server and the first-use setup.  Safe to call when another helper already
// serves the ports: the listeners simply fail to bind and the caller then exits through ServeHelper().
void StartServer();
} // namespace captures
