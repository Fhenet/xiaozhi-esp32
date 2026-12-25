#include "zero_memory.h"

#include <nvs.h>
#include <esp_log.h>
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "mcp_server.h"

#define TAG "ZeroMemory"

namespace {
constexpr char kNamespace[] = "zero_mem";
constexpr int kSlots = 6;
constexpr size_t kMaxContent = 360;

struct Entry {
    int slot;
    int sequence;
    std::string category;
    std::string content;
};

bool ReadEntry(nvs_handle_t nvs, int slot, Entry& entry) {
    char key[8];
    snprintf(key, sizeof(key), "slot%d", slot);
    size_t size = 0;
    if (nvs_get_str(nvs, key, nullptr, &size) != ESP_OK || size < 2 || size > 640) return false;
    std::string raw(size, '\0');
    if (nvs_get_str(nvs, key, raw.data(), &size) != ESP_OK) return false;
    auto json = cJSON_Parse(raw.c_str());
    if (!json) return false;
    auto seq = cJSON_GetObjectItemCaseSensitive(json, "seq");
    auto category = cJSON_GetObjectItemCaseSensitive(json, "category");
    auto content = cJSON_GetObjectItemCaseSensitive(json, "content");
    bool valid = cJSON_IsNumber(seq) && cJSON_IsString(category) && cJSON_IsString(content);
    if (valid) {
        entry = {slot, seq->valueint, category->valuestring, content->valuestring};
    }
    cJSON_Delete(json);
    return valid;
}

std::vector<Entry> ReadEntries(nvs_handle_t nvs) {
    std::vector<Entry> entries;
    for (int slot = 0; slot < kSlots; ++slot) {
        Entry entry{};
        if (ReadEntry(nvs, slot, entry)) entries.push_back(std::move(entry));
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return a.sequence > b.sequence;
    });
    return entries;
}

std::string Lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

ToolResult Save(const PropertyList& properties) {
    const auto category = properties["category"].value<std::string>();
    const auto content = properties["content"].value<std::string>();
    if (content.empty() || content.size() > kMaxContent) {
        return std::unexpected("Memory content must be between 1 and 360 characters");
    }
    nvs_handle_t nvs;
    auto err = nvs_open(kNamespace, NVS_READWRITE, &nvs);
    if (err != ESP_OK) return std::unexpected("Could not open local memory storage");
    int32_t sequence = 0;
    nvs_get_i32(nvs, "sequence", &sequence);
    const int slot = static_cast<int>((sequence < 0 ? 0 : sequence) % kSlots);
    cJSON* json = cJSON_CreateObject();
    if (!json || !cJSON_AddNumberToObject(json, "seq", sequence + 1) ||
        !cJSON_AddStringToObject(json, "category", category.c_str()) ||
        !cJSON_AddStringToObject(json, "content", content.c_str())) {
        if (json) cJSON_Delete(json);
        nvs_close(nvs);
        return std::unexpected("Could not encode local memory");
    }
    char key[8];
    snprintf(key, sizeof(key), "slot%d", slot);
    char* encoded = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    if (!encoded) {
        nvs_close(nvs);
        return std::unexpected("Could not encode local memory");
    }
    err = nvs_set_str(nvs, key, encoded);
    cJSON_free(encoded);
    if (err == ESP_OK) err = nvs_set_i32(nvs, "sequence", sequence + 1);
    if (err == ESP_OK) err = nvs_commit(nvs);
    nvs_close(nvs);
    if (err != ESP_OK) return std::unexpected("Could not persist local memory");
    ESP_LOGI(TAG, "Saved local memory in slot %d", slot);
    cJSON* result = cJSON_CreateObject();
    cJSON_AddBoolToObject(result, "saved", true);
    cJSON_AddNumberToObject(result, "slot", slot);
    cJSON_AddStringToObject(result, "category", category.c_str());
    return result;
}

ToolResult List(const PropertyList&) {
    nvs_handle_t nvs;
    if (nvs_open(kNamespace, NVS_READONLY, &nvs) != ESP_OK) return std::string("No local memories yet");
    auto entries = ReadEntries(nvs);
    nvs_close(nvs);
    cJSON* result = cJSON_CreateArray();
    for (const auto& entry : entries) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "slot", entry.slot);
        cJSON_AddStringToObject(item, "category", entry.category.c_str());
        cJSON_AddStringToObject(item, "content", entry.content.c_str());
        cJSON_AddItemToArray(result, item);
    }
    return result;
}

ToolResult Search(const PropertyList& properties) {
    const auto query = Lower(properties["query"].value<std::string>());
    if (query.empty()) return std::unexpected("Enter a search term");
    nvs_handle_t nvs;
    if (nvs_open(kNamespace, NVS_READONLY, &nvs) != ESP_OK) return std::string("No matching local memories");
    auto entries = ReadEntries(nvs);
    nvs_close(nvs);
    cJSON* result = cJSON_CreateArray();
    for (const auto& entry : entries) {
        if (Lower(entry.content).find(query) != std::string::npos ||
            Lower(entry.category).find(query) != std::string::npos) {
            cJSON* item = cJSON_CreateObject();
            cJSON_AddNumberToObject(item, "slot", entry.slot);
            cJSON_AddStringToObject(item, "category", entry.category.c_str());
            cJSON_AddStringToObject(item, "content", entry.content.c_str());
            cJSON_AddItemToArray(result, item);
        }
    }
    return result;
}

ToolResult Delete(const PropertyList& properties) {
    const int slot = properties["slot"].value<int>();
    if (slot < 0 || slot >= kSlots) return std::unexpected("Invalid memory slot");
    nvs_handle_t nvs;
    if (nvs_open(kNamespace, NVS_READWRITE, &nvs) != ESP_OK)
        return std::unexpected("Could not open local memory storage");
    char key[8];
    snprintf(key, sizeof(key), "slot%d", slot);
    auto err = nvs_erase_key(nvs, key);
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;
    if (err == ESP_OK) err = nvs_commit(nvs);
    nvs_close(nvs);
    if (err != ESP_OK) return std::unexpected("Could not delete local memory");
    return true;
}
} // namespace

namespace ZeroMemory {
void RegisterTools(McpServer& server) {
    server.AddTool("self.memory.save",
        "Save an important, durable user-approved or clearly useful fact in ZERO's local memory. "
        "Do not save passwords, secrets, or sensitive personal data. The device keeps the six most recent memories across reboots. "
        "Use category profile, episodic, or project.",
        PropertyList({Property("category", kPropertyTypeString),
                      Property("content", kPropertyTypeString).SetMaxLength(kMaxContent)}), Save);
    server.AddTool("self.memory.list",
        "List the memories stored locally on ZERO. Use when the user asks what ZERO remembers.",
        PropertyList(), List);
    server.AddTool("self.memory.search",
        "Search ZERO's local memories by a short keyword or phrase.",
        PropertyList({Property("query", kPropertyTypeString).SetMaxLength(80)}), Search);
    server.AddTool("self.memory.delete",
        "Delete a local memory by its slot number. List memories first and confirm which slot the user means.",
        PropertyList({Property("slot", kPropertyTypeInteger, 0, kSlots - 1)}), Delete);
}
}
