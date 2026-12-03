/*
 * Copyright (C) 2018-2023 Andrei Kopats
 * Copyright (C) 2023-...  Diego Iastrubni <diegoiast@gmail.com>
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <QHash>
#include <QList>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

namespace Qutepart {

class Context;
typedef QSharedPointer<Context> ContextPtr;

class ContextSwitcher {
  public:
    ContextSwitcher();
    ContextSwitcher(int popsCount, const QStringList &contextNames, const QString &contextOperation);

    QString toString() const;
    bool isNull() const;

    void resolveContextReferences(const QHash<QString, ContextPtr> &contexts, QString &error);

    int popsCount() const { return _popsCount; }
    // The contexts pushed after the pops, the new current one last: "A!B" pushes A, then B
    const QList<ContextPtr> &contexts() const { return _contexts; }

  protected:
    int _popsCount;
    QStringList contextNames;
    QList<ContextPtr> _contexts;
    QString contextOperation;
};

} // namespace Qutepart
