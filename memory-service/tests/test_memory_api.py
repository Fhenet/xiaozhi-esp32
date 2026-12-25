import uuid

import pytest
from fastapi.testclient import TestClient

import app as memory_app


@pytest.fixture()
def client(tmp_path, monkeypatch):
    monkeypatch.setattr(memory_app, "DB_PATH", str(tmp_path / "test-memory.sqlite3"))
    monkeypatch.setattr(memory_app, "API_TOKEN", "test-token-" + ("x" * 40))
    with TestClient(memory_app.app) as test_client:
        yield test_client


def auth(client):
    return {"Authorization": "Bearer " + memory_app.API_TOKEN}


def test_health_does_not_require_auth(client):
    response = client.get("/health")
    assert response.status_code == 200
    assert response.json()["status"] == "ok"


def test_memory_requires_token(client):
    response = client.get("/v1/memories")
    assert response.status_code == 401


def test_create_list_search_and_delete_memory(client):
    memory_id = str(uuid.uuid4())
    payload = {
        "id": memory_id,
        "category": "project",
        "content": "ZERO stable firmware uses nine custom expressions",
        "tags": ["ZERO", "firmware"],
    }

    created = client.post("/v1/memories", json=payload, headers=auth(client))
    assert created.status_code == 200
    assert created.json()["id"] == memory_id
    assert created.json()["category"] == "project"

    listed = client.get("/v1/memories?category=project", headers=auth(client))
    assert listed.status_code == 200
    assert [item["id"] for item in listed.json()] == [memory_id]

    found = client.get("/v1/memories/search?q=expressions", headers=auth(client))
    assert found.status_code == 200
    assert found.json()[0]["id"] == memory_id

    deleted = client.delete(f"/v1/memories/{memory_id}", headers=auth(client))
    assert deleted.status_code == 204
    assert client.get("/v1/memories", headers=auth(client)).json() == []


def test_upsert_is_idempotent_and_preserves_created_at(client):
    memory_id = str(uuid.uuid4())
    headers = auth(client)
    first = client.post(
        "/v1/memories",
        json={"id": memory_id, "category": "profile", "content": "Prefers concise answers"},
        headers=headers,
    )
    second = client.post(
        "/v1/memories",
        json={"id": memory_id, "category": "profile", "content": "Prefers concise Spanish answers"},
        headers=headers,
    )

    assert first.status_code == second.status_code == 200
    assert first.json()["created_at"] == second.json()["created_at"]
    assert second.json()["content"] == "Prefers concise Spanish answers"
    assert len(client.get("/v1/memories", headers=headers).json()) == 1


def test_rejects_invalid_category_and_empty_content(client):
    headers = auth(client)
    invalid_category = client.post(
        "/v1/memories",
        json={"id": str(uuid.uuid4()), "category": "secret", "content": "x"},
        headers=headers,
    )
    empty_content = client.post(
        "/v1/memories",
        json={"id": str(uuid.uuid4()), "category": "project", "content": ""},
        headers=headers,
    )
    assert invalid_category.status_code == 422
    assert empty_content.status_code == 422
