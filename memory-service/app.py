import hashlib
import os
import sqlite3
from contextlib import contextmanager
from datetime import datetime, timezone
from typing import Literal
from uuid import UUID

from fastapi import Depends, FastAPI, Header, HTTPException, Query
from pydantic import BaseModel, Field

DB_PATH = os.getenv("ZERO_MEMORY_DB", "/data/zero-memory.sqlite3")
API_TOKEN = os.getenv("ZERO_MEMORY_TOKEN", "")
MAX_TEXT = 4000

app = FastAPI(title="ZERO Private Memory", version="0.1.0")


@contextmanager
def db():
    os.makedirs(os.path.dirname(DB_PATH) or ".", exist_ok=True)
    conn = sqlite3.connect(DB_PATH, timeout=10)
    conn.row_factory = sqlite3.Row
    try:
        conn.execute("""
            CREATE TABLE IF NOT EXISTS memories (
                id TEXT PRIMARY KEY,
                category TEXT NOT NULL,
                content TEXT NOT NULL,
                tags TEXT NOT NULL DEFAULT '',
                created_at TEXT NOT NULL,
                updated_at TEXT NOT NULL,
                content_hash TEXT NOT NULL
            )
        """)
        conn.execute("CREATE INDEX IF NOT EXISTS idx_memories_category ON memories(category)")
        yield conn
        conn.commit()
    finally:
        conn.close()


def authorize(authorization: str | None = Header(default=None)):
    if not API_TOKEN or len(API_TOKEN) < 32:
        raise HTTPException(status_code=503, detail="Service token is not configured securely")
    expected = "Bearer " + API_TOKEN
    if authorization is None or not hashlib.sha256(authorization.encode()).digest() == hashlib.sha256(expected.encode()).digest():
        raise HTTPException(status_code=401, detail="Unauthorized")


class MemoryIn(BaseModel):
    id: UUID
    category: Literal["profile", "episodic", "project"]
    content: str = Field(min_length=1, max_length=MAX_TEXT)
    tags: list[str] = Field(default_factory=list, max_length=20)


class MemoryOut(BaseModel):
    id: str
    category: str
    content: str
    tags: list[str]
    created_at: str
    updated_at: str


@app.get("/health")
def health():
    return {"status": "ok", "service": "zero-private-memory"}


@app.post("/v1/memories", response_model=MemoryOut, dependencies=[Depends(authorize)])
def upsert_memory(item: MemoryIn):
    now = datetime.now(timezone.utc).isoformat()
    tags = ",".join(t.strip()[:40] for t in item.tags if t.strip())
    digest = hashlib.sha256((item.category + "\0" + item.content + "\0" + tags).encode()).hexdigest()
    with db() as conn:
        old = conn.execute("SELECT created_at FROM memories WHERE id=?", (str(item.id),)).fetchone()
        created = old["created_at"] if old else now
        conn.execute("""
            INSERT INTO memories(id, category, content, tags, created_at, updated_at, content_hash)
            VALUES(?,?,?,?,?,?,?)
            ON CONFLICT(id) DO UPDATE SET
              category=excluded.category, content=excluded.content, tags=excluded.tags,
              updated_at=excluded.updated_at, content_hash=excluded.content_hash
        """, (str(item.id), item.category, item.content, tags, created, now, digest))
        return {"id": str(item.id), "category": item.category, "content": item.content,
                "tags": [t for t in tags.split(",") if t], "created_at": created, "updated_at": now}


@app.get("/v1/memories", response_model=list[MemoryOut], dependencies=[Depends(authorize)])
def list_memories(category: str | None = None, limit: int = Query(default=50, ge=1, le=100)):
    with db() as conn:
        if category:
            rows = conn.execute("SELECT * FROM memories WHERE category=? ORDER BY updated_at DESC LIMIT ?", (category, limit)).fetchall()
        else:
            rows = conn.execute("SELECT * FROM memories ORDER BY updated_at DESC LIMIT ?", (limit,)).fetchall()
    return [{"id": r["id"], "category": r["category"], "content": r["content"],
             "tags": [t for t in r["tags"].split(",") if t], "created_at": r["created_at"],
             "updated_at": r["updated_at"]} for r in rows]


@app.get("/v1/memories/search", response_model=list[MemoryOut], dependencies=[Depends(authorize)])
def search_memories(q: str = Query(min_length=2, max_length=120), limit: int = Query(default=10, ge=1, le=30)):
    # Basic SQLite text matching for the first prototype; semantic retrieval belongs in a later backend integration.
    terms = [term for term in q.split() if len(term) > 1][:8]
    if not terms:
        return []
    where = " OR ".join(["content LIKE ? OR tags LIKE ?" for _ in terms])
    params = []
    for term in terms:
        pattern = "%" + term.replace("%", "\\%").replace("_", "\\_") + "%"
        params.extend([pattern, pattern])
    params.append(limit)
    with db() as conn:
        rows = conn.execute(f"SELECT * FROM memories WHERE {where} ORDER BY updated_at DESC LIMIT ?", params).fetchall()
    return [{"id": r["id"], "category": r["category"], "content": r["content"],
             "tags": [t for t in r["tags"].split(",") if t], "created_at": r["created_at"],
             "updated_at": r["updated_at"]} for r in rows]


@app.delete("/v1/memories/{memory_id}", status_code=204, dependencies=[Depends(authorize)])
def delete_memory(memory_id: UUID):
    with db() as conn:
        conn.execute("DELETE FROM memories WHERE id=?", (str(memory_id),))
    return None
