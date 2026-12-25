import asyncio
import os
import sys
from pathlib import Path
from uuid import uuid4

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client


SERVER_PATH = Path(__file__).parents[1] / "mcp_server.py"


def test_stdio_protocol_matches_xiaozhi_backend_client(tmp_path):
    async def exercise():
        db_path = tmp_path / "stdio-memory.sqlite3"
        env = {**os.environ, "ZERO_MEMORY_DB": str(db_path)}
        params = StdioServerParameters(
            command=sys.executable,
            args=[str(SERVER_PATH)],
            env=env,
        )

        async with stdio_client(params) as (read_stream, write_stream):
            async with ClientSession(read_stream, write_stream) as session:
                await session.initialize()

                listed = await session.list_tools()
                names = {tool.name for tool in listed.tools}
                assert {
                    "memory_save",
                    "memory_search",
                    "memory_list",
                    "memory_delete",
                }.issubset(names)

                memory_id = str(uuid4())
                saved = await session.call_tool(
                    "memory_save",
                    arguments={
                        "category": "project",
                        "content": "ZERO MCP stdio integration test",
                        "tags": ["ZERO", "integration"],
                        "memory_id": memory_id,
                    },
                )
                assert not saved.is_error

                searched = await session.call_tool(
                    "memory_search",
                    arguments={"query": "stdio integration"},
                )
                assert not searched.is_error
                assert memory_id in str(searched)

                deleted = await session.call_tool(
                    "memory_delete",
                    arguments={"memory_id": memory_id},
                )
                assert not deleted.is_error
                assert memory_id in str(deleted)

    asyncio.run(exercise())
