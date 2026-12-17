#pragma once

#include <QSettings>
#include <QString>

// The choices the Settings page owns, in one place.
//
// The page writes these keys and the compress and decompress pages read them.
// Keeping the names and the meaning of the numbers here is what stops the page
// that writes a setting and the code that reads it from drifting apart, which
// would leave a switch on screen that changes nothing.
namespace AppSettings {

inline const char* const kOrganisation = "HuffmanCompressor";
inline const char* const kApplication = "HuffmanCompressor";

// What happens when the chosen output name is already taken.
enum class Collision { Ask = 0, Rename = 1, Overwrite = 2 };

// Empty means "next to the file being read".
inline QString outputDirectory() {
    QSettings settings(kOrganisation, kApplication);
    return settings.value("outputDirectory").toString();
}

inline void setOutputDirectory(const QString& directory) {
    QSettings settings(kOrganisation, kApplication);
    settings.setValue("outputDirectory", directory);
}

inline Collision collisionPolicy() {
    QSettings settings(kOrganisation, kApplication);
    return static_cast<Collision>(settings.value("collisionPolicy", 0).toInt());
}

inline void setCollisionPolicy(Collision policy) {
    QSettings settings(kOrganisation, kApplication);
    settings.setValue("collisionPolicy", static_cast<int>(policy));
}

// True stops a batch queue at the first file that fails.
inline bool stopBatchOnError() {
    QSettings settings(kOrganisation, kApplication);
    return settings.value("stopBatchOnError", false).toBool();
}

inline void setStopBatchOnError(bool stop) {
    QSettings settings(kOrganisation, kApplication);
    settings.setValue("stopBatchOnError", stop);
}

}  // namespace AppSettings
