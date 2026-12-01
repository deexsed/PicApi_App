#pragma once

#include <QHash>
#include <QMap>
#include <QReadWriteLock>
#include <QTranslator>

class JsonTranslator final : public QTranslator
{
public:
    explicit JsonTranslator(QObject *parent = nullptr);

    static const QMap<QString, QString> &availableLanguages();
    QString setLanguage(const QString &preference);
    bool isEmpty() const override;
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation = nullptr, int n = -1) const override;

private:
    using Catalog = QHash<QString, QHash<QString, QString>>;

    static Catalog loadCatalog(const QString &language);

    const Catalog m_english;
    mutable QReadWriteLock m_lock;
    Catalog m_active;
};
