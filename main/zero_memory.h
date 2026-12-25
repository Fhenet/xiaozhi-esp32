#ifndef ZERO_MEMORY_H
#define ZERO_MEMORY_H

class McpServer;

namespace ZeroMemory {
// Registers bounded, persistent on-device memory tools for ZERO.
void RegisterTools(McpServer& server);
}

#endif
