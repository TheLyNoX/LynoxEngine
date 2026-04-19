#pragma once

#include <QObject>
#include "../core/PinType.h"

// ─────────────────────────────────────────────
//  AppSettings  (Single Responsibility)
//
//  Central place for all user-configurable settings.
//  Persisted via QSettings.
// ─────────────────────────────────────────────
class AppSettings : public QObject {
    Q_OBJECT
public:
    static AppSettings& instance();

    // Clock tick duration in seconds (> 0)
    double clockTickSeconds() const;
    void   setClockTickSeconds(double secs);

    // Types de pins custom (délégué à PinTypeRegistry)
    PinType addCustomPinType(int bits, const QString& name,
                             const QColor& colorOn  = QColor(0xff,0xaa,0x00),
                             const QColor& colorOff = QColor(0x44,0x33,0x00));
    bool    removeCustomPinType(PinType id);

    void save();
    void load();

signals:
    void clockTickSecondsChanged(double secs);
    void pinTypesChanged();

private:
    AppSettings();
    double m_clockTickSeconds = 0.5;
};
