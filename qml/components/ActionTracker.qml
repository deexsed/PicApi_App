import QtQuick

/**
 * @brief Компонент для автоматического отслеживания действий пользователя в QML
 * 
 * Использование:
 * ActionTracker {
 *     id: tracker
 *     userActionTracker: userActionTracker
 * }
 * 
 * Затем в компонентах:
 * tracker.recordAction("Page navigation", {"page": "Gallery"})
 */
QtObject {
    id: root
    
    property var userActionTracker: null
    
    /**
     * @brief Записать действие пользователя
     */
    function recordAction(description, details) {
        if (userActionTracker) {
            userActionTracker.recordUserAction(description, details || {})
        }
    }
    
    /**
     * @brief Записать переход на страницу
     */
    function recordPageNavigation(pageName) {
        recordAction("Page navigation: " + pageName, {
            "page": pageName,
            "type": "PageNavigation"
        })
    }
    
    /**
     * @brief Записать просмотр изображения
     */
    function recordImageView(imageId, imageIndex) {
        recordAction("Image view", {
            "imageId": imageId,
            "imageIndex": imageIndex,
            "type": "ImageView"
        })
    }
    
    /**
     * @brief Записать изменение избранного
     */
    function recordFavoriteToggle(imageId, isFavorite) {
        recordAction("Favorite toggle", {
            "imageId": imageId,
            "isFavorite": isFavorite,
            "type": "FavoriteToggle"
        })
    }
    
    /**
     * @brief Записать изменение настроек
     */
    function recordSettingsChange(settingName, oldValue, newValue) {
        recordAction("Settings change: " + settingName, {
            "setting": settingName,
            "oldValue": oldValue,
            "newValue": newValue,
            "type": "SettingsChange"
        })
    }
    
    /**
     * @brief Записать запрос к API
     */
    function recordApiRequest(apiId, category, nsfw) {
        recordAction("API request", {
            "apiId": apiId,
            "category": category,
            "nsfw": nsfw,
            "type": "ApiRequest"
        })
    }
    
    /**
     * @brief Записать поиск
     */
    function recordSearch(query) {
        recordAction("Search", {
            "query": query,
            "type": "Search"
        })
    }
    
    /**
     * @brief Записать изменение фильтра
     */
    function recordFilterChange(filterType, value) {
        recordAction("Filter change", {
            "filterType": filterType,
            "value": value,
            "type": "FilterChange"
        })
    }
    
    /**
     * @brief Записать ошибку
     */
    function recordError(errorMessage, errorCode) {
        if (userActionTracker) {
            userActionTracker.recordError(errorMessage, errorCode || "", [], {})
        }
    }
}

