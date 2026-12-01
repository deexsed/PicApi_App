#pragma once

#include <QString>

namespace CredentialStore {
enum class ReadStatus { Found, Missing, Unavailable };

struct ReadResult {
    ReadStatus status;
    QString secret;
};

ReadResult read(const QString &key);
// An empty secret removes the entry.
bool write(const QString &key, const QString &secret);
}
