#include "dbcrypto.h"

#include <QFile>
#include <QtEndian>
#include <cstring>
#include <sodium.h>

namespace DbCrypto {

namespace {
constexpr char kMagic[9] = {'A', 'I', 'K', 'K', 'U', 'E', 'N', 'C', '\x01'};
constexpr std::size_t kMagicSize = sizeof(kMagic);
constexpr std::size_t kNonceBytes = crypto_aead_xchacha20poly1305_ietf_NPUBBYTES;
constexpr std::size_t kTagBytes = crypto_aead_xchacha20poly1305_ietf_ABYTES;
constexpr std::size_t kHeaderSize = kMagicSize + 1 + 8 + 8 + kSaltBytes + kNonceBytes; // 66 bytes

static_assert(kKeyBytes == crypto_aead_xchacha20poly1305_ietf_KEYBYTES, "Key size mismatch");
static_assert(kSaltBytes == crypto_pwhash_SALTBYTES, "Salt size mismatch");

bool deriveKey(const QString &password, const std::array<unsigned char, kSaltBytes> &salt,
               quint64 opsLimit, quint64 memLimit, std::array<unsigned char, kKeyBytes> *keyOut,
               QString *errorOut) {
    if (!ensureInitialized()) {
        if (errorOut)
            *errorOut = QStringLiteral("libsodium initialization failed");
        return false;
    }

    QByteArray utf8 = password.toUtf8();
    const int rc = crypto_pwhash(
        keyOut->data(),
        keyOut->size(),
        utf8.constData(),
        static_cast<unsigned long long>(utf8.size()),
        salt.data(),
        static_cast<unsigned long long>(opsLimit),
        static_cast<std::size_t>(memLimit),
        crypto_pwhash_ALG_ARGON2ID13);

    if (!utf8.isEmpty())
        sodium_memzero(utf8.data(), static_cast<std::size_t>(utf8.size()));

    if (rc != 0) {
        sodium_memzero(keyOut->data(), keyOut->size());
        if (errorOut)
            *errorOut = QStringLiteral("Key derivation failed (out of memory or invalid parameters)");
        return false;
    }
    return true;
}
} // namespace

KeyMaterial::~KeyMaterial() {
    wipe();
}

KeyMaterial::KeyMaterial(KeyMaterial &&other) noexcept
    : key(other.key),
      salt(other.salt),
      opsLimit(other.opsLimit),
      memLimit(other.memLimit),
      valid(other.valid) {
    other.wipe();
}

KeyMaterial &KeyMaterial::operator=(KeyMaterial &&other) noexcept {
    if (this != &other) {
        wipe();
        key = other.key;
        salt = other.salt;
        opsLimit = other.opsLimit;
        memLimit = other.memLimit;
        valid = other.valid;
        other.wipe();
    }
    return *this;
}

void KeyMaterial::wipe() {
    sodium_memzero(key.data(), key.size());
    sodium_memzero(salt.data(), salt.size());
    opsLimit = 0;
    memLimit = 0;
    valid = false;
}

bool ensureInitialized() {
    static const bool ok = (sodium_init() >= 0);
    return ok;
}

bool isEncryptedHeader(const QByteArray &data) {
    return data.size() >= static_cast<qsizetype>(kMagicSize)
           && std::memcmp(data.constData(), kMagic, kMagicSize) == 0;
}

bool isEncryptedFile(const QString &filePath) {
    QFile file(filePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
        return false;
    return isEncryptedHeader(file.read(static_cast<qint64>(kMagicSize)));
}

bool createKeyMaterial(const QString &password, KeyMaterial *out, QString *errorOut) {
    if (!out)
        return false;
    out->wipe();

    if (!ensureInitialized()) {
        if (errorOut)
            *errorOut = QStringLiteral("libsodium initialization failed");
        return false;
    }

    randombytes_buf(out->salt.data(), out->salt.size());
    out->opsLimit = crypto_pwhash_OPSLIMIT_INTERACTIVE;
    out->memLimit = crypto_pwhash_MEMLIMIT_INTERACTIVE;

    if (!deriveKey(password, out->salt, out->opsLimit, out->memLimit, &out->key, errorOut)) {
        out->wipe();
        return false;
    }
    out->valid = true;
    return true;
}

bool verifyPassword(const QString &password, const KeyMaterial &expected) {
    if (!expected.valid)
        return false;
    std::array<unsigned char, kKeyBytes> candidate{};
    const bool derived = deriveKey(password, expected.salt, expected.opsLimit, expected.memLimit, &candidate, nullptr);
    const bool match = derived && (sodium_memcmp(candidate.data(), expected.key.data(), kKeyBytes) == 0);
    sodium_memzero(candidate.data(), candidate.size());
    return match;
}

bool encryptBytes(const QByteArray &plaintext, const KeyMaterial &material,
                  QByteArray *ciphertextOut, QString *errorOut) {
    if (!ciphertextOut || !material.valid) {
        if (errorOut)
            *errorOut = QStringLiteral("Encryption key is not available");
        return false;
    }
    if (!ensureInitialized()) {
        if (errorOut)
            *errorOut = QStringLiteral("libsodium initialization failed");
        return false;
    }

    std::array<unsigned char, kNonceBytes> nonce{};
    randombytes_buf(nonce.data(), nonce.size());

    QByteArray out;
    out.resize(static_cast<qsizetype>(kHeaderSize) + plaintext.size() + static_cast<qsizetype>(kTagBytes));

    char *hdr = out.data();
    std::memcpy(hdr, kMagic, kMagicSize);
    hdr[kMagicSize] = static_cast<char>(crypto_pwhash_ALG_ARGON2ID13);
    qToLittleEndian<quint64>(material.opsLimit, reinterpret_cast<uchar *>(hdr + kMagicSize + 1));
    qToLittleEndian<quint64>(material.memLimit, reinterpret_cast<uchar *>(hdr + kMagicSize + 9));
    std::memcpy(hdr + kMagicSize + 17, material.salt.data(), kSaltBytes);
    std::memcpy(hdr + kMagicSize + 17 + kSaltBytes, nonce.data(), kNonceBytes);

    unsigned long long ctLen = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_encrypt(
        reinterpret_cast<unsigned char *>(out.data() + kHeaderSize),
        &ctLen,
        reinterpret_cast<const unsigned char *>(plaintext.constData()),
        static_cast<unsigned long long>(plaintext.size()),
        reinterpret_cast<const unsigned char *>(out.constData()),
        static_cast<unsigned long long>(kHeaderSize),
        nullptr,
        nonce.data(),
        material.key.data());

    if (rc != 0) {
        if (errorOut)
            *errorOut = QStringLiteral("Encryption failed");
        return false;
    }

    out.resize(static_cast<qsizetype>(kHeaderSize + ctLen));
    *ciphertextOut = std::move(out);
    return true;
}

bool decryptBytes(const QByteArray &encryptedBlob, const QString &password,
                  QByteArray *plaintextOut, KeyMaterial *materialOut,
                  bool *wrongPasswordOut, QString *errorOut) {
    if (wrongPasswordOut)
        *wrongPasswordOut = false;
    if (!plaintextOut)
        return false;

    if (!isEncryptedHeader(encryptedBlob)
        || encryptedBlob.size() < static_cast<qsizetype>(kHeaderSize + kTagBytes)) {
        if (errorOut)
            *errorOut = QStringLiteral("Encrypted database header is invalid or truncated");
        return false;
    }

    const auto *hdr = reinterpret_cast<const unsigned char *>(encryptedBlob.constData());
    const int kdfAlg = hdr[kMagicSize];
    if (kdfAlg != crypto_pwhash_ALG_ARGON2ID13) {
        if (errorOut)
            *errorOut = QStringLiteral("Unsupported key derivation algorithm");
        return false;
    }

    const quint64 opsLimit = qFromLittleEndian<quint64>(hdr + kMagicSize + 1);
    const quint64 memLimit = qFromLittleEndian<quint64>(hdr + kMagicSize + 9);
    constexpr quint64 kMaxAllowedMem = 1024ULL * 1024ULL * 1024ULL;
    if (opsLimit < crypto_pwhash_OPSLIMIT_MIN || opsLimit > crypto_pwhash_OPSLIMIT_SENSITIVE * 4
        || memLimit < crypto_pwhash_MEMLIMIT_MIN || memLimit > kMaxAllowedMem) {
        if (errorOut)
            *errorOut = QStringLiteral("Encrypted database parameters are out of bounds");
        return false;
    }

    KeyMaterial mat;
    std::memcpy(mat.salt.data(), hdr + kMagicSize + 17, kSaltBytes);
    mat.opsLimit = opsLimit;
    mat.memLimit = memLimit;

    std::array<unsigned char, kNonceBytes> nonce{};
    std::memcpy(nonce.data(), hdr + kMagicSize + 17 + kSaltBytes, kNonceBytes);

    if (!deriveKey(password, mat.salt, mat.opsLimit, mat.memLimit, &mat.key, errorOut))
        return false;
    mat.valid = true;

    const qsizetype ctSize = encryptedBlob.size() - static_cast<qsizetype>(kHeaderSize);
    QByteArray plain;
    plain.resize(ctSize - static_cast<qsizetype>(kTagBytes));

    unsigned long long plainLen = 0;
    const int rc = crypto_aead_xchacha20poly1305_ietf_decrypt(
        reinterpret_cast<unsigned char *>(plain.data()),
        &plainLen,
        nullptr,
        reinterpret_cast<const unsigned char *>(encryptedBlob.constData() + kHeaderSize),
        static_cast<unsigned long long>(ctSize),
        hdr,
        static_cast<unsigned long long>(kHeaderSize),
        nonce.data(),
        mat.key.data());

    if (rc != 0) {
        mat.wipe();
        if (wrongPasswordOut)
            *wrongPasswordOut = true;
        if (errorOut)
            *errorOut = QStringLiteral("Authentication failed");
        return false;
    }

    plain.resize(static_cast<qsizetype>(plainLen));
    *plaintextOut = std::move(plain);
    if (materialOut)
        *materialOut = std::move(mat);
    return true;
}

void wipeBytes(QByteArray &bytes) {
    if (!bytes.isEmpty()) {
        sodium_memzero(bytes.data(), static_cast<std::size_t>(bytes.size()));
        bytes.clear();
    }
}

void secureWipeFile(const QString &filePath) {
    if (filePath.isEmpty())
        return;
    QFile file(filePath);
    if (file.exists()) {
        const qint64 size = file.size();
        if (size > 0 && file.open(QIODevice::ReadWrite)) {
            QByteArray zeros(65536, '\0');
            qint64 remaining = size;
            while (remaining > 0) {
                const qint64 chunk = qMin<qint64>(remaining, zeros.size());
                if (file.write(zeros.constData(), chunk) <= 0)
                    break;
                remaining -= chunk;
            }
            file.flush();
            file.close();
        }
        file.remove();
    }
}

} // namespace DbCrypto
