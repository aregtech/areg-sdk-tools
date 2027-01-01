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
 *  \copyright   © 2023-2027 Aregtech (Artak Avetyan).
 *  \file        lusan/model/log/LogSearchModel.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Log Search Model.
 *
 ************************************************************************/

#include "lusan/model/log/LogSearchModel.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"

#include <QRegularExpression>
#include <QAbstractItemModel>

LogSearchModel::LogSearchModel(QAbstractItemModel* logModel)
    : QObject       ( )
    , mLogModel     (logModel)
    , mSearchPhrase ( )
    , mCurrentText  ( )
    , mIsMatchCase  (false)
    , mIsMatchWord  (false)
    , mIsWildcard   (false)
    , mIsBackward   (false)
    , mRowBegin     (InvalidPos)
    , mRowFound     (InvalidPos)
    , mColFound     (static_cast<int>(InvalidPos))
    , mPosStart     (static_cast<int>(InvalidPos))
    , mPosEnd       (static_cast<int>(InvalidPos))
    , mChildFound   (-1)
    , mSearchChildren(false)
{
}

bool LogSearchModel::isValidPosition(uint32_t pos) const
{
    return  (pos != InvalidPos) && (pos != ReachedEnd) &&
            ((mLogModel != nullptr) && (mLogModel->rowCount() > static_cast<int>(pos)));
}

bool LogSearchModel::isValidPosition(const LogSearchModel::sFoundPos& pos) const
{
    return isValidPosition(pos.rowFound);
}

QString LogSearchModel::getFoundPhrase() const
{
    QString result;
    if ((mCurrentText.isEmpty() == false) && (mPosStart != static_cast<int>(InvalidPos)))
    {
        int count = (mPosEnd != static_cast<int>(InvalidPos)) && (mPosEnd >= mPosStart) ? mPosEnd - mPosStart : -1;
        result = mCurrentText.mid(mPosStart, count);
    }
    
    return result;
}

void LogSearchModel::resetSearch()
{
    mSearchPhrase.clear();
    mCurrentText.clear();
    mRowBegin       = InvalidPos;
    mRowFound       = InvalidPos;
    mColFound       = static_cast<int>(InvalidPos);
    mPosStart       = static_cast<int>(InvalidPos);
    mPosEnd         = static_cast<int>(InvalidPos);
    mChildFound     = -1;
    mIsMatchCase    = false;
    mIsMatchWord    = false;
    mIsWildcard     = false;
    mIsBackward     = false;
}

LogSearchModel::sFoundPos LogSearchModel::startSearch(const QString& searchPhrase, uint32_t startAt, bool isMatchCase, bool isMatchWord, bool isWildcard, bool isBackward)
{
    resetSearch();
    if (searchPhrase.isEmpty() || (mLogModel == nullptr))
        return LogSearchModel::sFoundPos{};

    mSearchPhrase= searchPhrase;
    mRowBegin    = isValidPosition(startAt) ? startAt : 0u;
    mIsMatchCase = isMatchCase;
    mIsMatchWord = isMatchWord;
    mIsWildcard  = isWildcard;
    mIsBackward  = isBackward;
    
    return nextSearch(mRowBegin);
}

LogSearchModel::sFoundPos LogSearchModel::stepSearch(uint32_t lastFound, bool isBackward)
{
    mIsBackward = isBackward;
    mRowBegin   = lastFound;
    LogSearchModel::sFoundPos result{ nextSearch(lastFound) };
    if ((isValidPosition(result) == false) && isValidPosition(lastFound))
    {
        // No other row has the phrase, the rest of the start row is still to check.
        result = startSearch(QString(mSearchPhrase), lastFound, mIsMatchCase, mIsMatchWord, mIsWildcard, isBackward);
    }

    return result;
}

LogSearchModel::sFoundPos LogSearchModel::nextSearch(uint32_t lastFound)
{
    LogSearchModel::sFoundPos result{};
    uint32_t startAt {lastFound};
    if (isValidPosition(startAt) == false)
        return result;

    // Going on from its own hit, the search stays in the child row of that hit.
    int32_t child{ (startAt == mRowFound) ? mChildFound : -1 };

    int32_t posStart{ static_cast<int32_t>(mPosStart) };
    int32_t posEnd  { static_cast<int32_t>(mPosEnd)   };
    bool    doSearch{ true };
    QRegularExpression regex(createRegex());
    
    do
    {
        bool found{false};
        if (mLogModel->hasIndex(startAt, 0))
        {
            if (_textAt(startAt, child, mCurrentText) == false)
                return result;

            found = mIsWildcard || mIsMatchWord ? wildcardMatch(mCurrentText, regex, posStart, posEnd) : stringMatch(mCurrentText, posStart, posEnd);
            if (found)
            {
                mRowFound         = startAt;
                mChildFound       = child;
                doSearch          = false;
                result.colFound   = 0;
                result.posEnd     = mPosEnd;
                result.posStart   = mPosStart;
                result.rowFound   = mRowFound;
                result.childFound = mChildFound;
            }
        }

        if (found == false)
        {
            mCurrentText.clear();
            _step(startAt, child);
            posStart = InvalidPos;
            posEnd   = InvalidPos;
            if ((startAt == mRowBegin) && (child < 0))
            {
                doSearch    = false;
                mRowFound   = InvalidPos;
                mChildFound = -1;
            }
        }
        
    } while (doSearch);
    
    return result;
}

int LogSearchModel::_childCount(uint32_t row) const
{
    if ((mSearchChildren == false) || (mLogModel == nullptr))
        return 0;

    // Asking a proxy for the child rows of a row without any would make it keep a mapping per row.
    const QModelIndex parent{ mLogModel->index(static_cast<int>(row), 0) };
    return (mLogModel->hasChildren(parent) ? mLogModel->rowCount(parent) : 0);
}

bool LogSearchModel::_textAt(uint32_t row, int32_t child, QString& text) const
{
    const QModelIndex index{ mLogModel->index(static_cast<int>(row), 0) };
    if (child >= 0)
    {
        text = mLogModel->index(child, 0, index).data(LoggingModelBase::SearchTextRole).toString();
        return true;
    }

    const areg::LogEntry* log{ mLogModel->data(index, static_cast<int>(Qt::ItemDataRole::UserRole)).value<const areg::LogEntry*>() };
    if (log == nullptr)
        return false;

    text = QString::fromUtf8(log->logMessage);
    return true;
}

void LogSearchModel::_step(uint32_t& row, int32_t& child) const
{
    const uint32_t rowCount{ static_cast<uint32_t>(mLogModel->rowCount(QModelIndex())) };
    if (mIsBackward == false)
    {
        if (child + 1 < _childCount(row))
        {
            ++ child;
        }
        else
        {
            row   = (row < (rowCount - 1)) ? row + 1 : 0;
            child = -1;
        }
    }
    else if (child >= 0)
    {
        -- child;
    }
    else
    {
        row   = (row == 0) ? rowCount - 1 : row - 1;
        child = _childCount(row) - 1;
    }
}

bool LogSearchModel::wildcardMatch(const QString& text, const QRegularExpression & regex, int posStart, int posEnd)
{
    int searchStart = text.isEmpty() == false ? positionStartSearch(text, posStart, posEnd) : -1;
    int foundStart = -1;
    int foundEnd = -1;
    
    if (searchStart >= 0)
    {
        if (mIsBackward == false)
        {
            // Forward search
            QRegularExpressionMatchIterator it = regex.globalMatch(text, searchStart);
            if (it.hasNext())
            {
                QRegularExpressionMatch match = it.next();
                foundStart = match.capturedStart();
                foundEnd = match.capturedEnd();
            }
        }
        else
        {
            // Backward search: find all matches up to searchStart, pick the last one before searchStart
            QRegularExpressionMatchIterator it = regex.globalMatch(text);
            while (it.hasNext())
            {
                QRegularExpressionMatch match = it.next();
                int s = match.capturedStart();
                int e = match.capturedEnd();
                if (e <= searchStart)
                {
                    foundStart = s;
                    foundEnd = e;
                }
                else
                {
                    break;
                }
            }
        }
    }
    
    if (foundStart != -1 && foundEnd != -1)
    {
        mPosStart = foundStart;
        mPosEnd   = foundEnd;
        return true;
    }
    else
    {
        mPosStart = static_cast<int32_t>(InvalidPos);
        mPosEnd   = static_cast<int32_t>(InvalidPos);
        return false;
    }
}

QList<uint64_t> LogSearchModel::collectMatches(void) const
{
    QList<uint64_t> result;
    if (mSearchPhrase.isEmpty() || (mLogModel == nullptr))
        return result;

    const bool byPattern{ mIsWildcard || mIsMatchWord };
    const QRegularExpression regex{ createRegex() };
    const Qt::CaseSensitivity sensitivity{ mIsMatchCase ? Qt::CaseSensitivity::CaseSensitive : Qt::CaseSensitivity::CaseInsensitive };
    const int rows{ mLogModel->rowCount(QModelIndex()) };

    for (int row = 0; row < rows; ++row)
    {
        const QModelIndex index{ mLogModel->index(row, 0) };
        const areg::LogEntry* log{ mLogModel->data(index, static_cast<int>(Qt::ItemDataRole::UserRole)).value<const areg::LogEntry*>() };
        if (log == nullptr)
            continue;

        const QString text{ QString::fromUtf8(log->logMessage) };
        if (byPattern ? regex.match(text).hasMatch() : text.contains(mSearchPhrase, sensitivity))
        {
            result.append(LogSearchModel::hitOf(static_cast<uint32_t>(row), -1));
        }

        const int children{ _childCount(static_cast<uint32_t>(row)) };
        for (int child = 0; child < children; ++child)
        {
            const QString note{ mLogModel->index(child, 0, index).data(LoggingModelBase::SearchTextRole).toString() };
            if (byPattern ? regex.match(note).hasMatch() : note.contains(mSearchPhrase, sensitivity))
            {
                result.append(LogSearchModel::hitOf(static_cast<uint32_t>(row), child));
            }
        }
    }

    return result;
}

QRegularExpression LogSearchModel::createRegex() const
{
    // Escape regex special characters except * and ?
    QString regexPattern = QRegularExpression::escape(mSearchPhrase);
    regexPattern.replace("\\*", ".*");
    regexPattern.replace("\\?", ".");
    
    // For whole word, use word boundaries, but treat '_' as a word boundary as well
    if (mIsMatchWord)
    {
        // Custom boundaries: start of string or non-word char (including '_'), and end of string or non-word char (including '_')
        // \b does not treat '_' as a boundary, so we use lookarounds
        regexPattern = QStringLiteral("(?:(?<=^)|(?<=[^\\w]|_))") + regexPattern + QStringLiteral("(?:(?=$)|(?=[^\\w]|_))");
    }
    
    QRegularExpression::PatternOptions options = mIsMatchCase ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption;
    return QRegularExpression(regexPattern, options);
}

bool LogSearchModel::wildcardMatch(const QString& text, int posStart, int posEnd)
{
    return wildcardMatch(text, createRegex(), posStart, posEnd);
}

bool LogSearchModel::stringMatch(const QString& text, int posStart, int posEnd)
{
    int searchStart = text.isEmpty() == false ? positionStartSearch(text, posStart, posEnd) : -1;
    int foundStart = -1;
    int foundEnd = -1;

    if (searchStart >= 0)
    {
        foundStart = mIsBackward == false
                        ? text.indexOf(mSearchPhrase, searchStart, mIsMatchCase ? Qt::CaseSensitivity::CaseSensitive : Qt::CaseSensitivity::CaseInsensitive)
                        : text.lastIndexOf(mSearchPhrase, searchStart, mIsMatchCase ? Qt::CaseSensitivity::CaseSensitive : Qt::CaseSensitivity::CaseInsensitive);
        foundEnd = foundStart >= 0 ? foundStart + static_cast<int>(mSearchPhrase.length()) : -1;
    }

    if (foundStart != -1 && foundEnd != -1)
    {
        mPosStart = foundStart;
        mPosEnd   = foundEnd;
        return true;
    }
    else
    {
        mPosStart = static_cast<int32_t>(InvalidPos);
        mPosEnd   = static_cast<int32_t>(InvalidPos);
        return false;
    }
}

int LogSearchModel::positionStartSearch(const QString& text, int posStart, int posEnd) const
{
    int searchStart = -1;
    if (mIsBackward == false)
    {
        if (posEnd == static_cast<int32_t>(InvalidPos))
        {
            searchStart = 0;
        }
        else if (posEnd + 1 < text.length())
        {
            searchStart = mPosEnd + 1;
        }
    }
    else
    {
        if (posStart == static_cast<int32_t>(InvalidPos))
        {
            searchStart = text.length() - 1;
        }
        else if (posStart >= 0)
        {
            searchStart = posStart - 1;
        }
    }

    return searchStart;
}
