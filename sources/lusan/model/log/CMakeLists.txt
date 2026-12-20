list(APPEND LUSAN_SRC
    ${LUSAN}/model/log/LiveLogsModel.cpp
    ${LUSAN}/model/log/LiveScopesModel.cpp
    ${LUSAN}/model/log/LoggingModelBase.cpp
    ${LUSAN}/model/log/LoggingScopesModelBase.cpp
    ${LUSAN}/model/log/LogClockSkew.cpp
    ${LUSAN}/model/log/LogIconFactory.cpp
    ${LUSAN}/model/log/LogSearchModel.cpp
    ${LUSAN}/model/log/LogFlatRowsModel.cpp
    ${LUSAN}/model/log/LogViewerFilter.cpp
    ${LUSAN}/model/log/OfflineLogsModel.cpp
    ${LUSAN}/model/log/OfflineScopesModel.cpp
    ${LUSAN}/model/log/ScopeLogViewerFilter.cpp
)

list(APPEND LUSAN_HDR
    ${LUSAN}/model/log/LiveLogsModel.hpp
    ${LUSAN}/model/log/LiveScopesModel.hpp
    ${LUSAN}/model/log/IELogColumn.hpp
    ${LUSAN}/model/log/IELogChildRows.hpp
    ${LUSAN}/model/log/IELogRowCondition.hpp
    ${LUSAN}/model/log/LoggingModelBase.hpp
    ${LUSAN}/model/log/LoggingScopesModelBase.hpp
    ${LUSAN}/model/log/LogClockSkew.hpp
    ${LUSAN}/model/log/LogIconFactory.hpp
    ${LUSAN}/model/log/LogSearchModel.hpp
    ${LUSAN}/model/log/LogFlatRowsModel.hpp
    ${LUSAN}/model/log/LogViewerFilter.hpp
    ${LUSAN}/model/log/OfflineLogsModel.hpp
    ${LUSAN}/model/log/OfflineScopesModel.hpp
    ${LUSAN}/model/log/ScopeLogViewerFilter.hpp
)
