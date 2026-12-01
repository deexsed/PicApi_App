#include "CredentialStore.h"

#if defined(Q_OS_WIN)
#include <windows.h>
#include <wincred.h>
#elif defined(Q_OS_MACOS)
#include <Security/Security.h>
#include <memory>
#include <type_traits>
#elif defined(PICAPI_HAVE_LIBSECRET)
#pragma push_macro("signals")
#undef signals
#include <libsecret/secret.h>
#pragma pop_macro("signals")
#endif

namespace {
const QString service = QStringLiteral("app.deetech.PicAPI");

#if defined(Q_OS_WIN)
std::wstring targetName(const QString &key)
{
    return (service + u'/' + key).toStdWString();
}
#elif defined(Q_OS_MACOS)
using CFHandle = std::unique_ptr<const void, decltype(&CFRelease)>;

using CFDictionaryHandle = std::unique_ptr<std::remove_pointer_t<CFMutableDictionaryRef>, decltype(&CFRelease)>;

CFDictionaryHandle keychainQuery(const QString &key)
{
    const auto serviceBytes = service.toUtf8();
    const auto keyBytes = key.toUtf8();
    const CFHandle serviceRef(CFStringCreateWithCString(nullptr, serviceBytes.constData(),
                                                       kCFStringEncodingUTF8), CFRelease);
    const CFHandle keyRef(CFStringCreateWithCString(nullptr, keyBytes.constData(),
                                                   kCFStringEncodingUTF8), CFRelease);
    CFMutableDictionaryRef query = CFDictionaryCreateMutable(nullptr, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFDictionarySetValue(query, kSecClass, kSecClassGenericPassword);
    CFDictionarySetValue(query, kSecAttrService, serviceRef.get());
    CFDictionarySetValue(query, kSecAttrAccount, keyRef.get());
    return CFDictionaryHandle(query, CFRelease);
}
#elif defined(PICAPI_HAVE_LIBSECRET)
const SecretSchema schema = {
    "app.deetech.PicAPI", SECRET_SCHEMA_NONE, {{"key", SECRET_SCHEMA_ATTRIBUTE_STRING}}
};
#endif
}

CredentialStore::ReadResult CredentialStore::read(const QString &key)
{
#if defined(Q_OS_WIN)
    const auto target = targetName(key);
    PCREDENTIALW credential = nullptr;
    if (!CredReadW(target.c_str(), CRED_TYPE_GENERIC, 0, &credential)) {
        return {GetLastError() == ERROR_NOT_FOUND ? ReadStatus::Missing : ReadStatus::Unavailable, {}};
    }
    const QString secret = QString::fromUtf8(
        reinterpret_cast<const char *>(credential->CredentialBlob), credential->CredentialBlobSize);
    CredFree(credential);
    return {ReadStatus::Found, secret};
#elif defined(Q_OS_MACOS)
    auto query = keychainQuery(key);
    CFDictionarySetValue(query.get(),
                         kSecReturnData, kCFBooleanTrue);
    CFTypeRef item = nullptr;
    const auto status = SecItemCopyMatching(query.get(), &item);
    if (status != errSecSuccess) {
        return {status == errSecItemNotFound ? ReadStatus::Missing : ReadStatus::Unavailable, {}};
    }
    const CFHandle value(item, CFRelease);
    const auto data = static_cast<CFDataRef>(value.get());
    return {ReadStatus::Found, QString::fromUtf8(reinterpret_cast<const char *>(CFDataGetBytePtr(data)),
                                                CFDataGetLength(data))};
#elif defined(PICAPI_HAVE_LIBSECRET)
    const auto account = key.toUtf8();
    GError *error = nullptr;
    gchar *value = secret_password_lookup_sync(&schema, nullptr, &error, "key", account.constData(), nullptr);
    if (error) {
        g_error_free(error);
        return {ReadStatus::Unavailable, {}};
    }
    if (!value) {
        return {ReadStatus::Missing, {}};
    }
    const QString secret = QString::fromUtf8(value);
    secret_password_free(value);
    return {ReadStatus::Found, secret};
#else
    Q_UNUSED(key);
    return {ReadStatus::Unavailable, {}};
#endif
}

bool CredentialStore::write(const QString &key, const QString &secret)
{
#if defined(Q_OS_WIN)
    auto target = targetName(key);
    if (secret.isEmpty()) {
        return CredDeleteW(target.c_str(), CRED_TYPE_GENERIC, 0) || GetLastError() == ERROR_NOT_FOUND;
    }

    QByteArray bytes = secret.toUtf8();
    if (bytes.size() > CRED_MAX_CREDENTIAL_BLOB_SIZE) {
        return false;
    }
    CREDENTIALW credential{};
    credential.Type = CRED_TYPE_GENERIC;
    credential.TargetName = target.data();
    credential.CredentialBlobSize = static_cast<DWORD>(bytes.size());
    credential.CredentialBlob = reinterpret_cast<LPBYTE>(bytes.data());
    credential.Persist = CRED_PERSIST_LOCAL_MACHINE;
    return CredWriteW(&credential, 0);
#elif defined(Q_OS_MACOS)
    auto query = keychainQuery(key);
    auto attributes = query.get();
    if (secret.isEmpty()) {
        const auto status = SecItemDelete(attributes);
        return status == errSecSuccess || status == errSecItemNotFound;
    }

    const auto bytes = secret.toUtf8();
    const CFHandle data(CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(bytes.constData()),
                                     bytes.size()), CFRelease);
    const auto changes = CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                                     &kCFTypeDictionaryValueCallBacks);
    const CFHandle changesHandle(changes, CFRelease);
    CFDictionarySetValue(changes, kSecValueData, data.get());
    const auto status = SecItemUpdate(attributes, changes);
    if (status != errSecItemNotFound) {
        return status == errSecSuccess;
    }

    CFDictionarySetValue(query.get(),
                         kSecValueData, data.get());
    return SecItemAdd(attributes, nullptr) == errSecSuccess;
#elif defined(PICAPI_HAVE_LIBSECRET)
    const auto account = key.toUtf8();
    GError *error = nullptr;
    if (secret.isEmpty()) {
        secret_password_clear_sync(&schema, nullptr, &error, "key", account.constData(), nullptr);
        const bool success = !error;
        g_clear_error(&error);
        return success;
    }

    const auto bytes = secret.toUtf8();
    const bool saved = secret_password_store_sync(&schema, SECRET_COLLECTION_DEFAULT, "PicAPI",
        bytes.constData(), nullptr, &error, "key", account.constData(), nullptr);
    g_clear_error(&error);
    return saved;
#else
    Q_UNUSED(key);
    Q_UNUSED(secret);
    return false;
#endif
}
