# ZERO Private Memory Service (prototype)

This is a private, self-hostable memory store for ZERO. It is a **standalone API prototype**, not yet connected to the Xiaozhi conversation backend or ESP32 firmware.

## Run on a Windows PC

1. Install Docker Desktop.
2. Copy `.env.example` to `.env`.
3. Generate a long random token (at least 32 characters) and put it in `.env`. Keep it private; never commit `.env`.
4. From this directory run:

   ```powershell
   docker compose up -d --build
   ```

5. Check `http://127.0.0.1:8765/health`.

The port is bound to loopback only. This intentionally prevents other devices on the LAN from reaching it until network access and TLS/VPN are configured deliberately. Do not expose this service directly to the public Internet.

## API

All `/v1` endpoints require `Authorization: Bearer <ZERO_MEMORY_TOKEN>`.

- `POST /v1/memories`: create/update a memory. Repeating the same UUID updates the same record, making retries idempotent.
- `GET /v1/memories?limit=50&category=project`: list memories.
- `GET /v1/memories/search?q=ZERO&limit=10`: basic keyword search.
- `DELETE /v1/memories/{uuid}`: delete a memory.
- `GET /health`: health check only; no memory content.

Example:

```powershell
$token = "your-secret-token"
$headers = @{ Authorization = "Bearer $token" }
Invoke-RestMethod -Method Post -Uri http://127.0.0.1:8765/v1/memories -Headers $headers -ContentType "application/json" -Body (@{
  id = "7b6d3c65-1c3f-4d7c-8df3-7c98b39b9f32"
  category = "project"
  content = "ZERO stable firmware is the nine-emotion build."
  tags = @("ZERO", "firmware")
} | ConvertTo-Json)
```

## Security and current limitations

- The token must be a high-entropy secret. The service refuses authenticated API calls if it is missing or shorter than 32 characters.
- The compose port binds to localhost. For remote ZERO access, use a private VPN or a TLS reverse proxy with firewall restrictions; do not simply change the bind address and expose plaintext HTTP.
- SQLite persists in a Docker volume. Back up that volume before upgrades or migrations.
- This prototype uses keyword search, not embeddings or semantic search.
- It does not ingest audio, transcribe conversations, decide automatically what is worth remembering, or connect to Xiaozhi yet.
- The ESP32 offline queue and authenticated synchronization client are not implemented here. The Xiaozhi backend/gateway integration point must be identified and implemented separately before ZERO can use this service automatically.
- Add user/device authorization, rate limiting, encrypted backups, retention policy, and operational monitoring before treating this as production-ready.
