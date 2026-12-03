#pragma once

#include <QString>

// Looking at the running programs through /proc, without starting a process.
namespace Processes {

// Whether any program's command line contains the text.
bool commandLineContains(const QString &text);

// How many running programs were started from a path that ends with the given
// text, such as "/ubuntu12_32/steam". It looks at the program itself, not at
// its arguments, so a shell or editor that merely mentions the name is not counted.
int countByProgram(const QString &pathSuffix);

}
