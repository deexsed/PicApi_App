#ifndef APIMODEL_H
#define APIMODEL_H

#include <QAbstractListModel>
#include <QPointer>

class SettingsManager;

class ApiModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    
public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        UrlRole,
        EnabledRole,
        IsNsfwRole,
        IsPredefinedRole
    };
    
    explicit ApiModel(QObject *parent = nullptr);
    ~ApiModel() override = default;
    
    void setSettingsManager(SettingsManager *manager);
    
    // QAbstractListModel interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QHash<int, QByteArray> roleNames() const override;
    
    int count() const { return rowCount(); }
    
    Q_INVOKABLE void loadFromSettings();
    Q_INVOKABLE void addApi(const QString &name, const QString &url);
    Q_INVOKABLE void updateApi(int index, const QString &name, const QString &url);
    Q_INVOKABLE void removeApi(int index);
    Q_INVOKABLE void setEnabled(int index, bool enabled);
    Q_INVOKABLE QVariantMap getApi(int index) const;
    Q_INVOKABLE QStringList getEnabledApiIds() const;
    
signals:
    void countChanged();
    
private slots:
    void onApisChanged();
    
private:
    struct ApiEntry {
        QString id;
        QString name;
        QString url;
        bool enabled = true;
        bool isNsfw = false;
        bool isPredefined = false;
    };
    
    QList<ApiEntry> m_apis;
    QPointer<SettingsManager> m_settingsManager;
};

#endif // APIMODEL_H

