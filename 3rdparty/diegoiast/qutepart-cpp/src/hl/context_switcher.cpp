/*
 * Copyright (C) 2018-2023 Andrei Kopats
 * Copyright (C) 2023-...  Diego Iastrubni <diegoiast@gmail.com>
 * SPDX-License-Identifier: MIT
 */

#include <utility>

#include "loader.h"

#include "context_switcher.h"

namespace Qutepart {

ContextSwitcher::ContextSwitcher() : _popsCount(0) {}

ContextSwitcher::ContextSwitcher(int popsCount, const QStringList &contextNames,
                                 const QString &contextOperation)
    : _popsCount(popsCount), contextNames(contextNames), contextOperation(contextOperation) {}

QString ContextSwitcher::toString() const { return contextOperation; }

bool ContextSwitcher::isNull() const { return contextOperation.isEmpty(); }

void ContextSwitcher::resolveContextReferences(const QHash<QString, ContextPtr> &contexts,
                                               QString &error) {
    for (const QString &contextName : std::as_const(contextNames)) {
        if (contextName.contains('#')) {
            // An external context that fails to load is left out of the switch
            if (ContextPtr external = loadExternalContext(contextName)) {
                _contexts.append(external);
            }
            continue;
        }

        if (!contexts.contains(contextName)) {
            error = QString("Failed to get context '%1'").arg(contextName);
            return;
        }
        _contexts.append(contexts[contextName]);
    }
}

} // namespace Qutepart
