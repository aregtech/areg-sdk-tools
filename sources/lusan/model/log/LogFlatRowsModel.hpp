#ifndef LUSAN_MODEL_LOG_LOGFLATROWSMODEL_HPP
#define LUSAN_MODEL_LOG_LOGFLATROWSMODEL_HPP
/************************************************************************
 *  This file is part of the Lusan project, an official component of the Areg SDK.
 *  Lusan is a graphical user interface (GUI) tool designed to support the development,
 *  debugging, and testing of applications built with the Areg Framework.
 *
 *  Lusan is available as free and open-source software under the Apache version 2.0 License,
 *  providing essential features for developers.
 *
 *  For detailed licensing terms, please refer to the LICENSE file included
 *  with this distribution or contact us at info[at]areg.tech.
 *
 *  \copyright   (c) 2023-2026 Aregtech (Artak Avetyan).
 *  \file        lusan/model/log/LogFlatRowsModel.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the log rows and their child rows as one flat list.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QAbstractProxyModel>

#include <cstdint>
#include <vector>

class LoggingModelBase;

/**
 * \class   LogFlatRowsModel
 * \brief   Shows the log rows of its source with the child rows of each row right under it,
 *          as one list a table draws. The source is the log model or a filter on top of it.
 *          A log row keeps its order, so a table row maps to a log row in O(log n) of the
 *          number of rows with children.
 **/
class LogFlatRowsModel : public QAbstractProxyModel
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit LogFlatRowsModel(QObject* parent = nullptr);

    virtual ~LogFlatRowsModel() = default;

//////////////////////////////////////////////////////////////////////////
// Attributes and operations
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Shows or hides the child rows. The rows are shown at start.
     **/
    void setChildRowsShown(bool show);

    /**
     * \brief   Returns true if the child rows are shown.
     **/
    inline bool childRowsShown() const;

    /**
     * \brief   Returns the number of child rows shown.
     **/
    inline int childRowTotal() const;

    /**
     * \brief   Returns true if the row of this model is a child row.
     **/
    bool isChildRow(int row) const;

    /**
     * \brief   Returns the row of this model of a log row of the source, or -1.
     **/
    int fromSourceRow(int sourceRow) const;

    /**
     * \brief   Returns the row of the source of a row of this model. A child row answers the
     *          row of its log row.
     **/
    int toSourceRow(int row) const;

    /**
     * \brief   Returns the log model under the source, or nullptr.
     **/
    LoggingModelBase* logModel() const;

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
public:
    void setSourceModel(QAbstractItemModel* sourceModel) override;

    QModelIndex mapToSource(const QModelIndex& proxyIndex) const override;
    QModelIndex mapFromSource(const QModelIndex& sourceIndex) const override;

    QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex& child) const override;
    QModelIndex sibling(int row, int column, const QModelIndex& idx) const override;
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    bool hasChildren(const QModelIndex& parent = QModelIndex()) const override;

    using QObject::parent;

//////////////////////////////////////////////////////////////////////////
// Hidden members
//////////////////////////////////////////////////////////////////////////
private:
    //!< Reads again which source rows have children.
    void _rebuild();

    //!< Returns the place in the list of rows with children of the first one at or after the row.
    int _placeOf(int sourceRow) const;

    //!< Returns the row of this model of a log row of the source.
    int _flatOf(int sourceRow) const;

    //!< Returns the source row of the log row with the database id, or -1.
    int _sourceRowOfId(uint32_t rowId) const;

    //!< Counts the child rows before each row with children again, from the place on.
    void _sumFrom(int place);

    void _onRowsInserted(const QModelIndex& parent, int first, int last);
    void _onRowsAboutToBeRemoved(const QModelIndex& parent, int first, int last);
    void _onRowsRemoved(const QModelIndex& parent, int first, int last);
    void _onDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles);
    void _onLayoutAboutToBeChanged();
    void _onLayoutChanged();

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    std::vector<int>    mParents;   //!< The source rows with children shown, in order.
    std::vector<int>    mCounts;    //!< The number of children of each of them.
    std::vector<int>    mBefore;    //!< The number of children before each of them; one more entry holds the total.
    bool                mShown;     //!< True if the child rows are shown.
    bool                mPending;   //!< True between a begin and an end of a change this model passes on.
    QList<QPersistentModelIndex>    mLayoutProxy;   //!< The kept indexes of this model during a layout change.
    QList<QPersistentModelIndex>    mLayoutSource;  //!< The source indexes they stood for.
    QList<bool>                     mLayoutChild;   //!< Whether each of them was a child row.
    QList<QMetaObject::Connection>  mConnections;   //!< The connections to the source.

private:
    LogFlatRowsModel(const LogFlatRowsModel&) = delete;
    LogFlatRowsModel& operator = (const LogFlatRowsModel&) = delete;
};

//////////////////////////////////////////////////////////////////////////
// LogFlatRowsModel class inline methods.
//////////////////////////////////////////////////////////////////////////

inline bool LogFlatRowsModel::childRowsShown() const
{
    return mShown;
}

inline int LogFlatRowsModel::childRowTotal() const
{
    return (mBefore.empty() ? 0 : mBefore.back());
}

#endif  // LUSAN_MODEL_LOG_LOGFLATROWSMODEL_HPP
