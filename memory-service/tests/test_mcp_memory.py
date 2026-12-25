import importlib.util
import uuid
from pathlib import Path

import pytest

MODULE_PATH = Path(__file__).parents[1] / "mcp_server.py"
SPEC = importlib.util.spec_from_file_location("zero_memory_mcp_server", MODULE_PATH)
memory = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(memory)


@pytest.fixture()
def isolated_db(tmp_path, monkeypatch):
    monkeypatch.setattr(memory, "DB_PATH", tmp_path / "zero-memory-test.sqlite3")


def test_save_search_list_update_and_delete(isolated_db):
    identifier = str(uuid.uuid4())
    first = memory.memory_save("project", "ZERO uses nine screen expressions", ["ZERO", "display"], identifier)
    assert first["id"] == identifier
    assert first["category"] == "project"

    found = memory.memory_search("screen expressions")
    assert len(found) == 1
    assert found[0]["id"] == identifier

    listed = memory.memory_list(category="project")
    assert len(listed) == 1

    updated = memory.memory_save("project", "ZERO keeps the nine expressions unchanged", ["ZERO"], identifier)
    assert updated["created_at"] == first["created_at"]
    assert updated["content"] != first["content"]
    assert len(memory.memory_list()) == 1

    deleted = memory.memory_delete(identifier)
    assert deleted == {"deleted": True, "id": identifier}
    assert memory.memory_list() == []


def test_rejects_invalid_category_empty_and_oversized_content(isolated_db):
    with pytest.raises(ValueError):
        memory.memory_save("secret", "not allowed")
    with pytest.raises(ValueError):
        memory.memory_save("profile", "   ")
    with pytest.raises(ValueError):
        memory.memory_save("profile", "x" * (memory.MAX_CONTENT + 1))


def test_search_validates_query_and_category(isolated_db):
    with pytest.raises(ValueError):
        memory.memory_search("x")
    with pytest.raises(ValueError):
        memory.memory_search("valid query", category="unknown")


def test_delete_requires_uuid(isolated_db):
    with pytest.raises(ValueError):
        memory.memory_delete("not-a-uuid")
