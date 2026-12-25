"""Local stdio MCP server for ZERO's private SQLite memory.

The Xiaozhi backend launches this process directly. It does not listen on a network
port; access is limited to the local backend process and this user's OS account.
"""
import os
import sqlite3
from datetime import datetime, timezone
from pathlib import Path
from uuid import UUID, uuid4

from mcp.server.fastmcp import FastMCP

DB_PATH = Path(os.environ.get("ZERO_MEMORY_DB", str(Path.home() / ".zero" / "memory.sqlite3")))
MAX_CONTENT = 4000
VALID_CATEGORIES = {"profile", "episodic", "project"}

mcp = FastMCP("ZERO Private Memory")


def connect():
    DB_PATH.parent.mkdir(parents=True, exist_ok=True)
    conn = sqlite3.connect(DB_PATH, timeout=10)
    conn.row_factory = sqlite3.Row
    conn.execute("""
        CREATE TABLE IF NOT EXISTS memories (
            id TEXT PRIMARY KEY,
            category TEXT NOT NULL CHECK(category IN ('profile','episodic','project')),
            content TEXT NOT NULL,
            tags TEXT NOT NULL DEFAULT '',
            created_at TEXT NOT NULL,
            updated_at TEXT NOT NULL
        )
    """)
    conn.execute("CREATE INDEX IF NOT EXISTS idx_memory_category ON memories(category)")
    return conn


def row_to_dict(row):
    return {
        "id": row["id"],
        "category": row["category"],
        "content": row["content"],
        "tags": [tag for tag in row["tags"].split(",") if tag],
        "created_at": row["created_at"],
        "updated_at": row["updated_at"],
    }


@mcp.tool()
def memory_save(category: str, content: str, tags: list[str] | None = None, memory_id: str | None = None) -> dict:
    """Save or update one durable memory. Never save passwords, API keys, or sensitive data without explicit user request."""
    if category not in VALID_CATEGORIES:
        raise ValueError("category must be profile, episodic, or project")
    content = content.strip()
    if not content or len(content) > MAX_CONTENT:
        raise ValueError(f"content must contain 1 to {MAX_CONTENT} characters")
    identifier = str(UUID(memory_id)) if memory_id else str(uuid4())
    clean_tags = [str(tag).strip()[:40] for tag in (tags or []) if str(tag).strip()][:20]
    now = datetime.now(timezone.utc).isoformat()
    with connect() as conn:
        previous = conn.execute("SELECT created_at FROM memories WHERE id=?", (identifier,)).fetchone()
        created = previous["created_at"] if previous else now
        conn.execute("""
            INSERT INTO memories(id,category,content,tags,created_at,updated_at)
            VALUES(?,?,?,?,?,?)
            ON CONFLICT(id) DO UPDATE SET category=excluded.category,
              content=excluded.content,tags=excluded.tags,updated_at=excluded.updated_at
        """, (identifier, category, content, ",".join(clean_tags), created, now))
        row = conn.execute("SELECT * FROM memories WHERE id=?", (identifier,)).fetchone()
        return row_to_dict(row)


@mcp.tool()
def memory_search(query: str, limit: int = 10, category: str | None = None) -> list[dict]:
    """Search durable memories by keywords. Use this before answering questions about remembered user facts or prior project decisions."""
    query = query.strip()
    if len(query) < 2 or len(query) > 120:
        raise ValueError("query must contain 2 to 120 characters")
    limit = max(1, min(int(limit), 30))
    terms = [term for term in query.split() if len(term) > 1][:8]
    clauses = []
    params = []
    for term in terms:
        clauses.append("(content LIKE ? ESCAPE '\\' OR tags LIKE ? ESCAPE '\\')")
        pattern = "%" + term.replace("\\", "\\\\").replace("%", "\\%").replace("_", "\\_") + "%"
        params.extend([pattern, pattern])
    sql = "SELECT * FROM memories WHERE (" + " OR ".join(clauses) + ")"
    if category:
        if category not in VALID_CATEGORIES:
            raise ValueError("invalid category")
        sql += " AND category=?"
        params.append(category)
    sql += " ORDER BY updated_at DESC LIMIT ?"
    params.append(limit)
    with connect() as conn:
        return [row_to_dict(row) for row in conn.execute(sql, params).fetchall()]


@mcp.tool()
def memory_list(category: str | None = None, limit: int = 50) -> list[dict]:
    """List saved memories. Use when the user asks what ZERO remembers."""
    limit = max(1, min(int(limit), 100))
    if category and category not in VALID_CATEGORIES:
        raise ValueError("invalid category")
    with connect() as conn:
        if category:
            rows = conn.execute("SELECT * FROM memories WHERE category=? ORDER BY updated_at DESC LIMIT ?", (category, limit)).fetchall()
        else:
            rows = conn.execute("SELECT * FROM memories ORDER BY updated_at DESC LIMIT ?", (limit,)).fetchall()
        return [row_to_dict(row) for row in rows]


@mcp.tool()
def memory_delete(memory_id: str) -> dict:
    """Delete a memory by its exact UUID. Search or list first and confirm the target with the user before deleting."""
    identifier = str(UUID(memory_id))
    with connect() as conn:
        cursor = conn.execute("DELETE FROM memories WHERE id=?", (identifier,))
        return {"deleted": cursor.rowcount == 1, "id": identifier}


if __name__ == "__main__":
    mcp.run(transport="stdio")
