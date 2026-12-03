#pragma once

#include <QString>

// Changes one `key = value` line of the user's games.toml and leaves the rest
// of the file alone: comments, other keys, [[game]] tables and blank lines stay
// exactly as the person wrote them.
namespace ConfigEditor {

// Returns text with `key = value` set in [section]. `value` is TOML as it is
// written in the file (use quote() for a string). An existing line for the key
// is replaced; otherwise the line goes after the section's last key, or the
// section is added at the end of the file.
QString setValue(const QString &text, const QString &section, const QString &key, const QString &value);

// A string as this app's small TOML reader takes it: in double quotes, with no
// escapes, so the text must not contain a quote or a line break.
QString quote(const QString &text);
bool quotable(const QString &text);

}
