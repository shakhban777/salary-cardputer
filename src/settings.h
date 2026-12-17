#pragma once

#include <cstdint>
#include <cstring>
#include <type_traits>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/gcm.h>
#include <mbedtls/platform_util.h>

namespace salary {

// Each record has its own nonce and authenticates its versioned NVS key name.
// The installation key is local to this device, but readable with full flash access.
class ProtectedSettings {
    mbedtls_ctr_drbg_context rng;
    mbedtls_gcm_context cipher;
    bool ready = false;

    template<class T>
    struct Record {
        unsigned char nonce[12];
        unsigned char tag[16];
        unsigned char ciphertext[sizeof(T)];
    };

public:
    ProtectedSettings() {
        mbedtls_ctr_drbg_init(&rng);
        mbedtls_gcm_init(&cipher);
    }
    ~ProtectedSettings() {
        mbedtls_gcm_free(&cipher);
        mbedtls_ctr_drbg_free(&rng);
    }
    ProtectedSettings(const ProtectedSettings&) = delete;
    ProtectedSettings& operator=(const ProtectedSettings&) = delete;

    template<class Storage>
    bool begin(Storage& keys, bool allowCreate, int (*entropy)(void*, unsigned char*, size_t)) {
        if (mbedtls_ctr_drbg_seed(&rng, entropy, nullptr, nullptr, 0) != 0) return false;
        unsigned char key[32] = {};
        bool ok = false;
        if (keys.isKey("aes256")) {
            ok = keys.getBytes("aes256", key, sizeof(key)) == sizeof(key);
        } else if (allowCreate && mbedtls_ctr_drbg_random(&rng, key, sizeof(key)) == 0) {
            ok = keys.putBytes("aes256", key, sizeof(key)) == sizeof(key);
        }
        ready = ok && mbedtls_gcm_setkey(&cipher, MBEDTLS_CIPHER_ID_AES, key, 256) == 0;
        mbedtls_platform_zeroize(key, sizeof(key));
        return ready;
    }

    template<class Storage, class T>
    bool save(Storage& prefs, const char* name, const T& value) {
        static_assert(std::is_trivially_copyable<T>::value);
        Record<T> record;
        if (!ready || mbedtls_ctr_drbg_random(&rng, record.nonce, sizeof(record.nonce))) return false;
        if (mbedtls_gcm_crypt_and_tag(&cipher, MBEDTLS_GCM_ENCRYPT, sizeof(T),
                record.nonce, sizeof(record.nonce),
                reinterpret_cast<const unsigned char*>(name), std::strlen(name),
                reinterpret_cast<const unsigned char*>(&value), record.ciphertext,
                sizeof(record.tag), record.tag)) return false;
        return prefs.putBytes(name, &record, sizeof(record)) == sizeof(record);
    }

    template<class Storage, class T>
    bool load(Storage& prefs, const char* name, const char* legacy, T& value, bool (*valid)(const T&)) {
        if (!ready) return false;
        const bool migrating = !prefs.isKey(name);
        if (migrating && !prefs.isKey(legacy)) return true;
        T tmp{};
        bool ok = true;
        if (migrating) {
            ok = prefs.getBytes(legacy, &tmp, sizeof(tmp)) == sizeof(tmp) && valid(tmp)
                 && save(prefs, name, tmp);
        }
        // Read back and authenticate the committed record before deleting legacy data.
        Record<T> record;
        ok = ok && prefs.getBytes(name, &record, sizeof(record)) == sizeof(record)
             && mbedtls_gcm_auth_decrypt(&cipher, sizeof(T), record.nonce, sizeof(record.nonce),
                    reinterpret_cast<const unsigned char*>(name), std::strlen(name),
                    record.tag, sizeof(record.tag), record.ciphertext,
                    reinterpret_cast<unsigned char*>(&tmp)) == 0 && valid(tmp);
        // Retry cleanup after a power loss between committing the new record and removing the old one.
        if (ok && prefs.isKey(legacy)) ok = prefs.remove(legacy);
        if (ok) value = tmp;
        mbedtls_platform_zeroize(&tmp, sizeof(tmp));
        return ok;
    }
};

} // namespace salary
