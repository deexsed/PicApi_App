#include "ApiModel.h"
#include "SettingsManager.h"

ApiModel::ApiModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void ApiModel::setSettingsManager(SettingsManager *manager)
{
    if (m_settingsManager) {
        disconnect(m_settingsManager, nullptr, this, nullptr);
    }
    
    m_settingsManager = manager;
    
    if (m_settingsManager) {
        connect(m_settingsManager, &SettingsManager::customApisChanged,
                this, &ApiModel::onApisChanged);
    }
}

int ApiModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_apis.size();
}

QVariant ApiModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_apis.size())
        return QVariant();
    
    const ApiEntry &api = m_apis.at(index.row());
    
    switch (role) {
    case IdRole: return api.id;
    case NameRole: return api.name;
    case UrlRole: return api.url;
    case EnabledRole: return api.enabled;
    case IsNsfwRole: return api.isNsfw;
    case IsPredefinedRole: return api.isPredefined;
    default: return QVariant();
    }
}

bool ApiModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_apis.size())
        return false;
    
    ApiEntry &api = m_apis[index.row()];
    
    switch (role) {
    case EnabledRole:
        api.enabled = value.toBool();
        if (m_settingsManager) {
            if (api.isPredefined) {
                m_settingsManager->enablePredefinedApi(api.id, api.enabled);
            } else {
                m_settingsManager->setApiEnabled(api.id, api.enabled);
            }
        }
        emit dataChanged(index, index, {role});
        return true;
    default:
        return false;
    }
}

Qt::ItemFlags ApiModel::flags(const QModelIndex &index) const
{
    if (!index.isValid())
        return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable;
}

QHash<int, QByteArray> ApiModel::roleNames() const
{
    return {
        {IdRole, "apiId"},
        {NameRole, "name"},
        {UrlRole, "url"},
        {EnabledRole, "enabled"},
        {IsNsfwRole, "isNsfw"},
        {IsPredefinedRole, "isPredefined"}
    };
}

void ApiModel::loadFromSettings()
{
    if (!m_settingsManager) return;
    
    beginResetModel();
    m_apis.clear();
    
    // Load predefined APIs
    QVariantList predefined = m_settingsManager->getPredefinedApis();
    for (const QVariant &api : predefined) {
        QVariantMap a = api.toMap();
        ApiEntry entry;
        entry.id = a["id"].toString();
        entry.name = a["name"].toString();
        entry.url = a["url"].toString();
        entry.enabled = a["enabled"].toBool();
        entry.isNsfw = false;
        entry.isPredefined = true;
        
        // Если имя пустое, попробовать получить из baseUrl
        if (entry.name.isEmpty() && a.contains("baseUrl")) {
            entry.name = a["baseUrl"].toString();
        }
        
        m_apis.append(entry);
    }
    
    // Load custom APIs
    QVariantList custom = m_settingsManager->customApis();
    for (const QVariant &api : custom) {
        QVariantMap a = api.toMap();
        ApiEntry entry;
        entry.id = a["id"].toString();
        entry.name = a["name"].toString();
        entry.url = a["url"].toString();
        entry.enabled = a["enabled"].toBool();
        entry.isNsfw = a["isNsfw"].toBool();
        entry.isPredefined = false;
        m_apis.append(entry);
    }
    
    endResetModel();
    emit countChanged();
}

void ApiModel::addApi(const QString &name, const QString &url)
{
    if (!m_settingsManager) return;
    m_settingsManager->addApi(name, url);
}

void ApiModel::updateApi(int index, const QString &name, const QString &url)
{
    if (!m_settingsManager) return;
    if (index < 0 || index >= m_apis.size()) return;
    
    const ApiEntry &api = m_apis.at(index);
    if (api.isPredefined) return; // Can't edit predefined APIs
    
    m_settingsManager->updateApi(api.id, name, url);
}

void ApiModel::removeApi(int index)
{
    if (!m_settingsManager) return;
    if (index < 0 || index >= m_apis.size()) return;
    
    const ApiEntry &api = m_apis.at(index);
    if (api.isPredefined) return; // Can't remove predefined APIs
    
    m_settingsManager->removeApi(api.id);
}

void ApiModel::setEnabled(int index, bool enabled)
{
    if (index < 0 || index >= m_apis.size()) return;
    setData(this->index(index), enabled, EnabledRole);
}

QVariantMap ApiModel::getApi(int index) const
{
    if (index < 0 || index >= m_apis.size()) return QVariantMap();
    
    const ApiEntry &api = m_apis.at(index);
    QVariantMap result;
    result["id"] = api.id;
    result["name"] = api.name;
    result["url"] = api.url;
    result["enabled"] = api.enabled;
    result["isNsfw"] = api.isNsfw;
    result["isPredefined"] = api.isPredefined;
    return result;
}

QStringList ApiModel::getEnabledApiIds() const
{
    QStringList result;
    for (const ApiEntry &api : m_apis) {
        if (api.enabled) {
            result.append(api.id);
        }
    }
    return result;
}

void ApiModel::onApisChanged()
{
    // Загружаем настройки только если модель уже инициализирована
    // Это предотвращает лишние обновления при инициализации
    if (m_settingsManager && !m_apis.isEmpty()) {
        loadFromSettings();
    }
}

