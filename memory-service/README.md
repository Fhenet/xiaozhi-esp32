# ZERO Private Memory (prototype)

This branch contains two pieces:

- `app.py`: standalone REST API prototype for future device synchronization.
- `mcp_server.py`: local stdio MCP server that the self-hosted Xiaozhi backend can launch as a child process. This is the first direct bridge from Xiaozhi's LLM tool-calling system to the private SQLite memory database.

The MCP bridge is local-process only: it does not open a TCP port and does not require a bearer token because Xiaozhi starts it directly on the same PC. Protect the Windows user account and the database file. Do not run the script from an untrusted account or expose it through a network wrapper.

## Connect the MCP server to self-hosted Xiaozhi on Windows

1. Clone/download this ZERO repository branch to a stable local folder on the PC.
2. Use the same Python environment as the Xiaozhi server, where its pinned `mcp==2.3.0` dependency is installed.
3. Find the absolute paths to that environment's `python.exe` and this branch's `memory-service\mcp_server.py`.
4. In the Xiaozhi server's `data` directory, create or merge the file `.mcp_server_settings.json`. Do not replace other MCP server entries. Add this entry under `mcpServers`:

   ```json
   {
     "ZERO-private-memory": {
       "command": "C:\\path\\to\\xiaozhi\\venv\\Scripts\\python.exe",
       "args": [
         "C:\\path\\to\\xiaozhi-esp32\\memory-service\\mcp_server.py"
       ],
       "env": {
         "ZERO_MEMORY_DB": "C:\\Users\\YOUR_USER\\.zero\\memory.sqlite3"
       }
     }
   }
   ```

5. Start/restart the Xiaozhi backend and inspect its log for the MCP server connection and tools `memory_save`, `memory_search`, `memory_list`, and `memory_delete`.
6. Test with non-sensitive sample data first. Ask the assistant to save a harmless project fact, then search/list it, restart Xiaozhi, and verify it remains.

The paths above are examples and must be replaced with the actual paths on the PC. The JSON file is stored in Xiaozhi's `data` directory, not in the repository root. The backend reads this file at startup.

## Memory tool behavior

- `memory_save`: create/update by UUID; categories are `profile`, `episodic`, and `project`.
- `memory_search`: basic SQLite keyword search (not semantic embeddings).
- `memory_list`: list memories, optionally by category.
- `memory_delete`: delete by exact UUID. The assistant must identify and confirm the target before deletion.

The server stores only explicit tool inputs. It does not record audio or automatically save full transcripts. Automatic extraction of durable facts still needs a carefully tested Xiaozhi prompt/policy; merely exposing tools does not guarantee the model will call them consistently.

## REST API prototype

The existing Docker Compose REST API remains available for later device synchronization:

- Copy `.env.example` to `.env`, generate a random token of at least 32 characters, then run `docker compose up -d --build`.
- Health: `http://127.0.0.1:8765/health`.
- Authenticated endpoints: `POST /v1/memories`, `GET /v1/memories`, `GET /v1/memories/search`, and `DELETE /v1/memories/{uuid}`.
- It binds to loopback only. Do not expose plaintext HTTP to the LAN or public Internet.

## Current limitations / safety

- This is an integration prototype, not production-ready memory.
- Search is keyword-based; semantic retrieval/embeddings are not implemented.
- The LLM's automatic memory extraction policy and retrieval prompt are not yet integrated or validated.
- The ESP32 offline queue, authenticated sync protocol, and PC-offline conflict handling are not implemented.
- Switching ZERO from the public Xiaozhi service to a self-hosted backend requires a separate, reversible device-server configuration change. This branch does not silently change the stable firmware endpoint.
- Before production: add device-level authorization for sync, retention controls, encrypted backups, migration/restore tests, audit logging, and stronger operational monitoring.
