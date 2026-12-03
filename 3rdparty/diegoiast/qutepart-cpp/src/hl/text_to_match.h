/*
 * Copyright (C) 2018-2023 Andrei Kopats
 * Copyright (C) 2023-...  Diego Iastrubni <diegoiast@gmail.com>
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <bitset>
#include <utility>

#include <QString>
#include <QStringView>
#include <QVarLengthArray>

namespace Qutepart {

/* A set of "word deliminator" characters, with O(1) membership testing.
 * Built once (when a rule's deliminator string is set) and reused on every
 * character checked while extracting a word - avoids rescanning the
 * deliminator string for every character of every candidate word.
 */
class DeliminatorSet {
  public:
    DeliminatorSet() = default;
    explicit DeliminatorSet(const QString &deliminators);

    bool contains(QChar ch) const;

  private:
    std::bitset<128> asciiChars_;
    QString nonAsciiChars_; // deliminators outside ASCII range; expected to be empty in practice
};

/* Returns a shared,long-lived set for `deliminators`.
 *
 * The keyword rules of a language without their own additional or weak
 * deliminators share one deliminator string, so handing them the same object
 * lets TextToMatch::word() cache its answer and hand it to each of them in
 * turn instead of re-scanning the word once per rule.
 */
const DeliminatorSet *sharedDeliminatorSet(const QString &deliminators);

/* Peace of text, which shall be matched.
 * Contains pre-calculated and pre-checked data for performance optimization
 */
class TextToMatch {
  public:
    TextToMatch(const QString &text, const QStringList &contextData);

    void shiftOnce();
    void shift(int count);

    bool isEmpty() const;

    // The text from here to the next deliminator, as KDE's keyword rule takes it
    QStringView word(const DeliminatorSet *deliminators) const;

    /* As in KDE: a keyword rule that saw a word and did not match does not match inside that word either.
     * The column it may match from again, per skip id (see KeywordRule::skipId), for the rest of the line.
     */
    int keywordSkipEnd(int skipId) const;
    void setKeywordSkipEnd(int skipId, int column) const;

    int currentColumnIndex;
    QString wholeLineText;
    QStringView text;
    int textLength;
    bool firstNonSpace;
    bool isWordStart;
    const QStringList *contextData;

  private:
    // The word at the current position, remembered for the rules that follow.
    mutable const DeliminatorSet *cachedWordDeliminators = nullptr;
    mutable QStringView cachedWord;

    mutable QVarLengthArray<std::pair<int, int>, 8> keywordSkipEnds;
};

} // namespace Qutepart
