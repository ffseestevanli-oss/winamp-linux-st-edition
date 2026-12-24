#pragma once

#include <QString>
#include <QStringList>

// The entry that "Register File Types" adds to the user's application menu.
// A package, or a tool that adds AppImages to the menu, may have made one
// already. Only one of them should be there.
namespace DesktopEntry {

struct Result {
    bool ok = false;
    QString path;            // the entry that opens this player
    QStringList otherBuilds; // the user's own entries that start another build
};

// Makes the entry, or uses the one that is there for this same program.
Result registerFileTypes();

// Earlier builds wrote an entry without an icon, also next to another one.
// Completes it, or removes it where another entry does its job.
void repair();

} // namespace DesktopEntry
