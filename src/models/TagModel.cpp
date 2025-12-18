#include "TagModel.h"
#include "ApiManager.h"

TagModel::TagModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void TagModel::setApiManager(ApiManager *manager)
{
    m_apiManager = manager;
}

int TagModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_tags.size();
}

QVariant TagModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tags.size())
        return QVariant();
    
    const TagEntry &tag = m_tags.at(index.row());
    
    switch (role) {
    case NameRole: return tag.name;
    case ApiIdRole: return tag.apiId;
    case IsSelectedRole: return tag.isSelected;
    case CategoryRole: return tag.category;
    default: return QVariant();
    }
}

bool TagModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tags.size())
        return false;
    
    if (role == IsSelectedRole) {
        m_tags[index.row()].isSelected = value.toBool();
        emit dataChanged(index, index, {role});
        return true;
    }
    
    return false;
}

QHash<int, QByteArray> TagModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {ApiIdRole, "apiId"},
        {IsSelectedRole, "isSelected"},
        {CategoryRole, "category"}
    };
}

void TagModel::setCurrentApi(const QString &api)
{
    if (m_currentApi != api) {
        m_currentApi = api;
        
        // Load cached tags or get from provider config
        if (m_tagCache.contains(api)) {
            updateTags(api, m_tagCache.value(api));
        } else if (m_apiManager) {
            // Теги теперь хранятся в конфигурации провайдера
            QStringList tags = m_apiManager->getCategories(api);
            if (!tags.isEmpty()) {
                updateTags(api, tags);
            }
        }
        
        emit currentApiChanged();
    }
}

void TagModel::loadTags(const QString &apiId)
{
    setCurrentApi(apiId);
}

void TagModel::selectTag(int index, bool selected)
{
    if (index >= 0 && index < m_tags.size()) {
        setData(this->index(index), selected, IsSelectedRole);
    }
}

void TagModel::selectAllTags(bool selected)
{
    for (int i = 0; i < m_tags.size(); ++i) {
        m_tags[i].isSelected = selected;
    }
    emit dataChanged(index(0), index(m_tags.size() - 1), {IsSelectedRole});
}

QStringList TagModel::getSelectedTags() const
{
    QStringList result;
    for (const TagEntry &tag : m_tags) {
        if (tag.isSelected) {
            result.append(tag.name);
        }
    }
    return result;
}

QString TagModel::getTag(int index) const
{
    if (index >= 0 && index < m_tags.size()) {
        return m_tags.at(index).name;
    }
    return QString();
}

void TagModel::updateTags(const QString &apiId, const QStringList &tags)
{
    // Cache the tags
    m_tagCache.insert(apiId, tags);
    
    // If this is the current API, update the model
    if (apiId == m_currentApi || m_currentApi.isEmpty()) {
        beginResetModel();
        m_tags.clear();
        
        for (const QString &tagName : tags) {
            TagEntry entry;
            entry.name = tagName;
            entry.apiId = apiId;
            entry.isSelected = false;
            
            // Categorize tags (simplified logic)
            if (tagName.contains("waifu") || tagName.contains("neko")) {
                entry.category = "character";
            } else if (tagName.contains("hug") || tagName.contains("kiss") || 
                       tagName.contains("pat") || tagName.contains("smile")) {
                entry.category = "action";
            } else {
                entry.category = "other";
            }
            
            m_tags.append(entry);
        }
        
        endResetModel();
        emit countChanged();
        emit tagsLoaded(apiId);
    }
}

void TagModel::addTagFromImage(const QString &tag, const QString &apiId)
{
    if (tag.isEmpty()) return;
    
    // Check if tag already exists
    for (const TagEntry &entry : m_tags) {
        if (entry.name == tag) {
            return; // Tag already exists
        }
    }
    
    // Add new tag
    beginInsertRows(QModelIndex(), m_tags.size(), m_tags.size());
    
    TagEntry entry;
    entry.name = tag;
    entry.apiId = apiId;
    entry.isSelected = false;
    
    // Categorize tags
    if (tag.contains("waifu") || tag.contains("neko")) {
        entry.category = "character";
    } else if (tag.contains("hug") || tag.contains("kiss") || 
               tag.contains("pat") || tag.contains("smile")) {
        entry.category = "action";
    } else {
        entry.category = "other";
    }
    
    m_tags.append(entry);
    
    endInsertRows();
    emit countChanged();
}

void TagModel::clearTags()
{
    if (m_tags.isEmpty()) return;
    
    beginResetModel();
    m_tags.clear();
    endResetModel();
    emit countChanged();
}

