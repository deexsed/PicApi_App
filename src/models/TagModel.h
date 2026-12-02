#ifndef TAGMODEL_H
#define TAGMODEL_H

#include <QAbstractListModel>
#include <QHash>
#include <QPointer>
#include <QSet>

class ApiManager;

class TagModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString currentApi READ currentApi WRITE setCurrentApi NOTIFY currentApiChanged)
    
public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        ApiIdRole,
        IsSelectedRole,
        CategoryRole
    };
    
    explicit TagModel(QObject *parent = nullptr);
    ~TagModel() override = default;
    
    void setApiManager(ApiManager *manager);
    
    // QAbstractListModel interface
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    QHash<int, QByteArray> roleNames() const override;
    
    int count() const { return rowCount(); }
    
    QString currentApi() const { return m_currentApi; }
    void setCurrentApi(const QString &api);
    
    Q_INVOKABLE void loadTags(const QString &apiId);
    Q_INVOKABLE void selectTag(int index, bool selected);
    Q_INVOKABLE void selectAllTags(bool selected);
    Q_INVOKABLE QStringList getSelectedTags() const;
    Q_INVOKABLE QString getTag(int index) const;
    Q_INVOKABLE QStringList findTags(const QString &query, const QStringList &apiIds) const;
    Q_INVOKABLE void addTagFromImage(const QString &tag, const QString &apiId);
    Q_INVOKABLE void clearTags();
    
public slots:
    void updateTags(const QString &apiId, const QStringList &tags);
    
signals:
    void countChanged();
    void currentApiChanged();
    void tagsLoaded(const QString &apiId);
    void catalogueChanged();
    
private:
    struct TagEntry {
        QString name;
        QString apiId;
        bool isSelected = false;
        QString category;
    };
    
    QPointer<ApiManager> m_apiManager;
    QList<TagEntry> m_tags;
    QSet<QString> m_visibleTagNames;
    QHash<QString, QSet<QString>> m_observedTags;
    QMap<QString, QStringList> m_tagCache;  // apiId -> tags
    QString m_currentApi;
};

#endif // TAGMODEL_H

