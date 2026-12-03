#pragma once

#include <QString>

// Cover art for Battle.net games, taken from Blizzard's own key art that the
// Battle.net client already keeps in its cache. Nothing is downloaded.
//
// The cache holds manifests. One lists the client's products, each with its
// product code (WoWF) and the name of its key art (world_of_warcraft#WOW_FOREVER_KEY_ART),
// and another maps that name to the hash that names the image file.
namespace BattleNetArt {

// Finds the key art of a Battle.net product code in the client's cache inside
// a Wine prefix, and copies it into destinationDir so it survives the client
// clearing its cache. Returns the copy, or an empty string when there is none.
QString findCover(const QString &prefix, const QString &product, const QString &destinationDir);

}
