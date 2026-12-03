KDE's `Repository` constructor always registers the `theme_data` resource. The application paints with colors derived
from its own palette and uses none of KDE's themes, so `theme-data.qrc` holds only this file: it is not a `*.theme`, and
the repository skips it.
