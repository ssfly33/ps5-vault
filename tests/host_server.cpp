// Host test launcher: starts the real VaultServer threads against the host shim.
#include "VaultServer.h"

#include <unistd.h>

int main()
{
	captures::StartServer();
	for (;;)
		pause();
}
