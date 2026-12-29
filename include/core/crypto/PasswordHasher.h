#pragma once

#include <QString>

namespace salaryreport::core {

class PasswordHasher {
public:
    static QString hashPassword(const QString& plain);
    static bool verifyPassword(const QString& plain, const QString& storedHash);

    static QString sha256Hex(const QString& input);
    static QString generateUuid();

    static QString encryptSecret(const QString& plain, const QString& keyMaterial);
    static QString decryptSecret(const QString& cipherBase64, const QString& keyMaterial);
};

} // namespace salaryreport::core
