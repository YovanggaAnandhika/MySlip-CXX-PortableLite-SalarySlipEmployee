#include "core/crypto/PasswordHasher.h"

#include <QByteArray>
#include <QCryptographicHash>
#include <QUuid>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace salaryreport::core {

QString PasswordHasher::hashPassword(const QString& plain) {
    unsigned char salt[16];
    RAND_bytes(salt, sizeof(salt));

    unsigned char out[32];
    const QByteArray utf8 = plain.toUtf8();
    PKCS5_PBKDF2_HMAC(utf8.constData(), utf8.size(), salt, sizeof(salt), 100000, EVP_sha256(), sizeof(out), out);

    const QByteArray saltHex = QByteArray(reinterpret_cast<const char*>(salt), sizeof(salt)).toHex();
    const QByteArray hashHex = QByteArray(reinterpret_cast<const char*>(out), sizeof(out)).toHex();
    return QStringLiteral("pbkdf2_sha256$100000$%1$%2").arg(QString::fromLatin1(saltHex), QString::fromLatin1(hashHex));
}

bool PasswordHasher::verifyPassword(const QString& plain, const QString& storedHash) {
    const QStringList parts = storedHash.split('$');
    if (parts.size() != 4 || parts[0] != QLatin1String("pbkdf2_sha256")) {
        return false;
    }
    bool ok = false;
    const int iterations = parts[1].toInt(&ok);
    if (!ok || iterations <= 0) {
        return false;
    }
    const QByteArray salt = QByteArray::fromHex(parts[2].toLatin1());
    const QByteArray expected = QByteArray::fromHex(parts[3].toLatin1());
    if (salt.isEmpty() || expected.isEmpty()) {
        return false;
    }
    QByteArray derived(expected.size(), 0);
    const QByteArray utf8 = plain.toUtf8();
    PKCS5_PBKDF2_HMAC(utf8.constData(), utf8.size(), reinterpret_cast<const unsigned char*>(salt.constData()),
                      salt.size(), iterations, EVP_sha256(), derived.size(),
                      reinterpret_cast<unsigned char*>(derived.data()));

    if (derived.size() != expected.size()) {
        return false;
    }
    return CRYPTO_memcmp(derived.constData(), expected.constData(), static_cast<size_t>(expected.size())) == 0;
}

QString PasswordHasher::sha256Hex(const QString& input) {
    return QString::fromLatin1(QCryptographicHash::hash(input.toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString PasswordHasher::generateUuid() {
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QString PasswordHasher::encryptSecret(const QString& plain, const QString& keyMaterial) {
    if (plain.isEmpty()) {
        return {};
    }
    const QByteArray key = QCryptographicHash::hash(keyMaterial.toUtf8(), QCryptographicHash::Sha256);
    unsigned char iv[12];
    RAND_bytes(iv, sizeof(iv));

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    QByteArray cipher;
    const QByteArray input = plain.toUtf8();
    cipher.resize(input.size() + 16);
    int len = 0;
    int totalLen = 0;
    unsigned char tag[16];

    EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr);
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, sizeof(iv), nullptr);
    EVP_EncryptInit_ex(ctx, nullptr, nullptr, reinterpret_cast<const unsigned char*>(key.constData()), iv);
    EVP_EncryptUpdate(ctx, reinterpret_cast<unsigned char*>(cipher.data()), &len,
                      reinterpret_cast<const unsigned char*>(input.constData()), input.size());
    totalLen = len;
    EVP_EncryptFinal_ex(ctx, reinterpret_cast<unsigned char*>(cipher.data()) + len, &len);
    totalLen += len;
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, sizeof(tag), tag);
    EVP_CIPHER_CTX_free(ctx);

    cipher.resize(totalLen);
    QByteArray packed;
    packed.append(reinterpret_cast<const char*>(iv), sizeof(iv));
    packed.append(reinterpret_cast<const char*>(tag), sizeof(tag));
    packed.append(cipher);
    return QString::fromLatin1(packed.toBase64());
}

QString PasswordHasher::decryptSecret(const QString& cipherBase64, const QString& keyMaterial) {
    if (cipherBase64.isEmpty()) {
        return {};
    }
    const QByteArray packed = QByteArray::fromBase64(cipherBase64.toLatin1());
    if (packed.size() < 28) {
        return {};
    }
    const QByteArray key = QCryptographicHash::hash(keyMaterial.toUtf8(), QCryptographicHash::Sha256);
    const unsigned char* iv = reinterpret_cast<const unsigned char*>(packed.constData());
    const unsigned char* tag = reinterpret_cast<const unsigned char*>(packed.constData() + 12);
    const unsigned char* cipherData = reinterpret_cast<const unsigned char*>(packed.constData() + 28);
    const int cipherLen = packed.size() - 28;

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    QByteArray plain(cipherLen, 0);
    int len = 0;
    int totalLen = 0;

    EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr);
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, 12, nullptr);
    EVP_DecryptInit_ex(ctx, nullptr, nullptr, reinterpret_cast<const unsigned char*>(key.constData()), iv);
    EVP_DecryptUpdate(ctx, reinterpret_cast<unsigned char*>(plain.data()), &len, cipherData, cipherLen);
    totalLen = len;
    EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, const_cast<unsigned char*>(tag));
    const int ok = EVP_DecryptFinal_ex(ctx, reinterpret_cast<unsigned char*>(plain.data()) + len, &len);
    EVP_CIPHER_CTX_free(ctx);

    if (ok <= 0) {
        return {};
    }
    plain.resize(totalLen + len);
    return QString::fromUtf8(plain);
}

} // namespace salaryreport::core
