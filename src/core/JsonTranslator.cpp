#include "JsonTranslator.h"
#include "Logger.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>

namespace {
const QString translationRoot = QStringLiteral(":/translations/");

QString bundledLanguage(const QStringList &preferences)
{
    const auto &languages = JsonTranslator::availableLanguages();
    for (QString code : preferences) {
        code = code.toLower();
        code.replace(u'_', u'-');
        const QString base = code.section(u'-', 0, 0);
        for (const QString &candidate : {code, base}) {
            if (languages.contains(candidate)) {
                return candidate;
            }
        }
    }
    return QStringLiteral("en");
}
}

JsonTranslator::JsonTranslator(QObject *parent)
    : QTranslator(parent)
    , m_english(loadCatalog(QStringLiteral("en")))
{
}

const QMap<QString, QString> &JsonTranslator::availableLanguages()
{
    static const auto languages = [] {
        QMap<QString, QString> result;
        const QDir directory(translationRoot);
        for (const auto &code : directory.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            QFile file(directory.filePath(code + QStringLiteral("/meta.json")));
            if (!file.open(QIODevice::ReadOnly)) {
                continue;
            }
            const auto meta = QJsonDocument::fromJson(file.readAll()).object();
            const QString name = meta.value(QStringLiteral("name")).toString();
            if (meta.value(QStringLiteral("language")).toString() == code && !name.isEmpty()) {
                result.insert(code, name);
            } else {
                qCWarning(logTranslations).noquote() << "Invalid translation metadata" << file.fileName();
            }
        }
        return result;
    }();
    return languages;
}

QString JsonTranslator::setLanguage(const QString &preference)
{
    const QString language = bundledLanguage(preference == QStringLiteral("auto")
        ? QLocale::system().uiLanguages() : QStringList{preference});
    Catalog catalog = language == QStringLiteral("en") ? Catalog{} : loadCatalog(language);
    QWriteLocker locker(&m_lock);
    m_active.swap(catalog);
    return language;
}

bool JsonTranslator::isEmpty() const
{
    return m_english.isEmpty();
}

QString JsonTranslator::translate(const char *context, const char *sourceText,
                                  const char *, int) const
{
    if (!context || !sourceText) {
        return {};
    }

    const QString contextName = QString::fromUtf8(context);
    const QString source = QString::fromUtf8(sourceText);
    auto lookup = [&](const Catalog &catalog) -> QString {
        const auto messages = catalog.constFind(contextName);
        return messages == catalog.cend() ? QString{} : messages->value(source);
    };

    QReadLocker locker(&m_lock);
    const QString localized = lookup(m_active);
    return localized.isNull() ? lookup(m_english) : localized;
}

JsonTranslator::Catalog JsonTranslator::loadCatalog(const QString &language)
{
    const QDir directory(translationRoot + language);
    const QStringList sections = directory.entryList({QStringLiteral("*.json")}, QDir::Files);
    Catalog catalog;

    for (const QString &section : sections) {
        if (section == QStringLiteral("meta.json")) {
            continue;
        }
        QFile file(directory.filePath(section));
        if (!file.open(QIODevice::ReadOnly)) {
            qCWarning(logTranslations).noquote() << "Cannot open translation section" << file.fileName();
            continue;
        }
        QJsonParseError error;
        const auto document = QJsonDocument::fromJson(file.readAll(), &error);
        const auto contexts = document.object().value(QStringLiteral("contexts")).toObject();
        if (error.error != QJsonParseError::NoError || contexts.isEmpty()) {
            qCWarning(logTranslations).noquote() << "Invalid translation section" << file.fileName() << error.errorString();
            continue;
        }
        for (auto context = contexts.constBegin(); context != contexts.constEnd(); ++context) {
            const auto messages = context.value().toObject();
            auto &entries = catalog[context.key()];
            for (auto message = messages.constBegin(); message != messages.constEnd(); ++message) {
                const QString translated = message.value().toString();
                if (!translated.isEmpty()) {
                    entries.insert(message.key(), translated);
                }
            }
        }
    }
    return catalog;
}
