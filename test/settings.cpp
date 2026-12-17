#include "settings.h"
#include "sync.h"
#include <algorithm>
#include <cassert>
#include <map>
#include <string>
#include <vector>

struct Storage {
    std::map<std::string, std::vector<unsigned char>> records;
    bool writeError = false, eraseError = false;

    bool isKey(const char* name) { return records.count(name); }
    size_t getBytes(const char* name, void* out, size_t size) {
        if (!isKey(name) || records.at(name).size() > size) return 0;
        auto& bytes = records.at(name);
        std::memcpy(out, bytes.data(), bytes.size());
        return bytes.size();
    }
    size_t putBytes(const char* name, const void* data, size_t size) {
        if (writeError) return 0;
        auto* first = static_cast<const unsigned char*>(data);
        records[name].assign(first, first + size);
        return size;
    }
    bool remove(const char* name) { return !eraseError && records.erase(name); }
};

// Reproducible entropy for host tests only.
int entropy(void*, unsigned char* out, size_t size) {
    static unsigned char byte = 0;
    while (size--) *out++ = ++byte;
    return 0;
}

bool valid(const Network& n) { return !n.ssid[32] && !n.password[63]; }

int main() {
    Storage keys, prefs;
    Network old{"Example", "test-password"}, out;
    prefs.putBytes("wifi", &old, sizeof(old));
    salary::ProtectedSettings first;
    assert(first.begin(keys, true, entropy));
    prefs.writeError = true;
    assert(!first.load(prefs, "wifi_v1", "wifi", out, valid));
    assert(!out.ssid[0] && prefs.isKey("wifi") && !prefs.isKey("wifi_v1"));
    prefs.writeError = false;
    prefs.eraseError = true;
    assert(!first.load(prefs, "wifi_v1", "wifi", out, valid));
    assert(prefs.isKey("wifi") && prefs.isKey("wifi_v1"));
    prefs.eraseError = false;

    salary::ProtectedSettings reboot;
    assert(reboot.begin(keys, false, entropy));
    assert(reboot.load(prefs, "wifi_v1", "wifi", out, valid));
    assert(!prefs.isKey("wifi") && std::memcmp(&old, &out, sizeof(old)) == 0);
    auto encrypted = prefs.records.at("wifi_v1");
    assert(std::search(encrypted.begin(), encrypted.end(), old.password,
                       old.password + std::strlen(old.password)) == encrypted.end());
    assert(reboot.save(prefs, "wifi_v1", old));
    assert(prefs.records.at("wifi_v1") != encrypted);

    out = {};
    prefs.records["wrong"] = encrypted;
    assert(!reboot.load(prefs, "wrong", "unused", out, valid));
    prefs.putBytes("wifi", &old, sizeof(old));
    for (size_t i = 0; i < encrypted.size(); ++i) {
        prefs.records["wifi_v1"] = encrypted;
        prefs.records["wifi_v1"][i] ^= 1;
        assert(!reboot.load(prefs, "wifi_v1", "wifi", out, valid));
        assert(!out.ssid[0] && !out.password[0]);
    }
    prefs.records["wifi_v1"].pop_back();
    assert(!reboot.load(prefs, "wifi_v1", "wifi", out, valid));
    prefs.records["wifi_v1"] = encrypted;
    Storage missing;
    salary::ProtectedSettings locked;
    assert(!locked.begin(missing, false, entropy));
    assert(!locked.save(prefs, "wifi_v1", old) && missing.records.empty());
    salary::ProtectedSettings other;
    assert(other.begin(missing, true, entropy));
    assert(!other.load(prefs, "wifi_v1", "wifi", out, valid));
    assert(!out.ssid[0]);
    assert(reboot.save(prefs, "wifi_v1", Network{}));
    assert(reboot.load(prefs, "wifi_v1", "wifi", out, valid));
    assert(!out.ssid[0] && !prefs.isKey("wifi"));
}
