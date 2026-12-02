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
        connect(m_settingsManager, &SettingsManager::customApisChanged, this, &ApiModel::loadFromSettings);
        connect(m_settingsManager, &SettingsManager::providerSettingsChanged, this, &ApiModel::loadFromSettings);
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
    
    if (role != EnabledRole || !m_settingsManager)
        return false;
    const QString id = m_apis.at(index.row()).id;
    m_settingsManager->setApiEnabled(id, value.toBool());
    return true;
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
    
    for (const auto &provider : m_settingsManager->providers()) {
        m_apis.append(ApiEntry{provider.id, provider.name, provider.baseUrl,
                               provider.enabled, false, provider.isBuiltIn});
    }

    endResetModel();
    emit countChanged();
    emit sourceNamesChanged();
}

void ApiModel::removeApi(int index)
{
    if (!m_settingsManager || index < 0 || index >= m_apis.size())
        return;
    const auto api = m_apis.at(index);
    if (!api.isPredefined)
        m_settingsManager->removeCustomApi(api.id);
}

void ApiModel::setEnabled(int index, bool enabled)
{
    if (index < 0 || index >= m_apis.size()) return;
    setData(this->index(index), enabled, EnabledRole);
}

QVariantMap ApiModel::sourceNames() const
{
    QVariantMap names;
    for (const auto &api : m_apis)
        names.insert(api.id, api.name);
    return names;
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

