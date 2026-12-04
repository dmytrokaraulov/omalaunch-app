#pragma once

#include <QString>

// Looking at the running programs through /proc, without starting a process.
namespace Processes {

// Whether any program's command line contains the text.
bool commandLineContains(const QString &text);

// Whether a program with this file name is running, in any folder, or, when a
// folder is given, any program from inside it. Only the program itself counts,
// with either kind of slash, so a launcher that merely has the game's path
// among its arguments does not. Letter case is ignored, as Windows games do.
bool programRunning(const QString &fileName, const QString &folder = {});

// How many running programs were started from a path that ends with the given
// text, such as "/ubuntu12_32/steam". It looks at the program itself, not at
// its arguments, so a shell or editor that merely mentions the name is not counted.
int countByProgram(const QString &pathSuffix);

}
