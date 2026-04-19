#include "AppSettings.h"
#include <QSettings>
#include <algorithm>

AppSettings& AppSettings::instance() {
    static AppSettings s;
    return s;
}

AppSettings::AppSettings() {
    load();
}

double AppSettings::clockTickSeconds() const {
    return m_clockTickSeconds;
}

void AppSettings::setClockTickSeconds(double secs) {
    if (secs <= 0.0) return;
    if (qFuzzyCompare(secs, m_clockTickSeconds)) return;
    m_clockTickSeconds = secs;
    emit clockTickSecondsChanged(secs);
}

// ─────────────────────────────────────────────
//  Types de pins custom (délégation à PinTypeRegistry)
// ─────────────────────────────────────────────
PinType AppSettings::addCustomPinType(int bits, const QString& name,
                                      const QColor& colorOn,
                                      const QColor& colorOff) {
    PinType id = PinTypeRegistry::instance().addCustomType(bits, name, colorOn, colorOff);
    // PinTypeRegistry::addCustomType() appelle déjà save()
    emit pinTypesChanged();
    return id;
}

bool AppSettings::removeCustomPinType(PinType id) {
    bool ok = PinTypeRegistry::instance().removeCustomType(id);
    if (ok) emit pinTypesChanged();
    return ok;
}

// ─────────────────────────────────────────────
//  Persistance
// ─────────────────────────────────────────────
void AppSettings::save() {
    QSettings s;
    s.setValue("clock/tickSeconds", m_clockTickSeconds);
    PinTypeRegistry::instance().save();
}

void AppSettings::load() {
    QSettings s;
    double val = s.value("clock/tickSeconds", 0.5).toDouble();
    m_clockTickSeconds = (val > 0.0) ? val : 0.5;
    PinTypeRegistry::instance().load();
}
