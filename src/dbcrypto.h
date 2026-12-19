#pragma once

#include <QByteArray>
#include <QString>
#include <array>
#include <cstddef>

namespace DbCrypto {

constexpr std::size_t kKeyBytes = 32;
constexpr std::size_t kSaltBytes = 16;

struct KeyMaterial {
    std::array<unsigned char, kKeyBytes> key{};
    std::array<unsigned char, kSaltBytes> salt{};
    quint64 opsLimit = 0;
    quint64 memLimit = 0;
    bool valid = false;

    KeyMaterial() = default;
    ~KeyMaterial();

    KeyMaterial(const KeyMaterial &) = default;
    KeyMaterial &operator=(const KeyMaterial &) = default;
    KeyMaterial(KeyMaterial &&other) noexcept;
    KeyMaterial &operator=(KeyMaterial &&other) noexcept;

    void wipe();
};

bool ensureInitialized();

// Returns true if the byte prefix or file on disk begins with Aikku's encrypted header.
bool isEncryptedHeader(const QByteArray &data);
bool isEncryptedFile(const QString &filePath);

// Derives a new key with a fresh random salt using Argon2id.
bool createKeyMaterial(const QString &password, KeyMaterial *out, QString *errorOut = nullptr);

// Constant-time verification of a password against existing key material.
bool verifyPassword(const QString &password, const KeyMaterial &expected);

// Encrypts plaintext SQLite bytes using XChaCha20-Poly1305 with a fresh random nonce
// and authenticates the header as associated data.
bool encryptBytes(const QByteArray &plaintext, const KeyMaterial &material,
                  QByteArray *ciphertextOut, QString *errorOut = nullptr);

// Decrypts an encrypted database blob, returning both the plaintext SQLite bytes
// and the derived key material for subsequent saves while unlocked.
bool decryptBytes(const QByteArray &encryptedBlob, const QString &password,
                  QByteArray *plaintextOut, KeyMaterial *materialOut = nullptr,
                  bool *wrongPasswordOut = nullptr, QString *errorOut = nullptr);

// Overwrites a byte buffer or file with zeros.
void wipeBytes(QByteArray &bytes);
void secureWipeFile(const QString &filePath);

} // namespace DbCrypto
