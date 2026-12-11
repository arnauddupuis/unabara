#ifndef CONFIG_H
#define CONFIG_H

#include <QObject>
#include <QSettings>
#include <QString>
#include <QFont>
#include <QColor>
#include <QMap>
#include <QHash>
#include <QStringList>
#include <QVariantMap>
#include "include/core/units.h"
#include "include/core/video_overlay_layout.h"

class Config : public QObject
{
    Q_OBJECT
    
    // General settings
    Q_PROPERTY(QString lastImportPath READ lastImportPath WRITE setLastImportPath NOTIFY lastImportPathChanged)
    Q_PROPERTY(QString lastExportPath READ lastExportPath WRITE setLastExportPath NOTIFY lastExportPathChanged)
    
    // Overlay settings
    Q_PROPERTY(QString templatePath READ templatePath WRITE setTemplatePath NOTIFY templatePathChanged)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY fontChanged)
    Q_PROPERTY(QColor labelColor READ labelColor WRITE setLabelColor NOTIFY labelColorChanged)
    Q_PROPERTY(QColor valueColor READ valueColor WRITE setValueColor NOTIFY valueColorChanged)
    Q_PROPERTY(double backgroundOpacity READ backgroundOpacity WRITE setBackgroundOpacity NOTIFY backgroundOpacityChanged)
    Q_PROPERTY(bool showDepth READ showDepth WRITE setShowDepth NOTIFY showDepthChanged)
    Q_PROPERTY(bool showTemperature READ showTemperature WRITE setShowTemperature NOTIFY showTemperatureChanged)
    Q_PROPERTY(bool showNDL READ showNDL WRITE setShowNDL NOTIFY showNDLChanged)
    Q_PROPERTY(bool showPressure READ showPressure WRITE setShowPressure NOTIFY showPressureChanged)
    Q_PROPERTY(bool showTime READ showTime WRITE setShowTime NOTIFY showTimeChanged)
    Q_PROPERTY(bool showCNS READ showCNS WRITE setShowCNS NOTIFY showCNSChanged)
    Q_PROPERTY(bool showMeanDepth READ showMeanDepth WRITE setShowMeanDepth NOTIFY showMeanDepthChanged)
    Q_PROPERTY(bool showMaxDepth READ showMaxDepth WRITE setShowMaxDepth NOTIFY showMaxDepthChanged)
    Q_PROPERTY(bool showGas READ showGas WRITE setShowGas NOTIFY showGasChanged)
    Q_PROPERTY(bool showTTS READ showTTS WRITE setShowTTS NOTIFY showTTSChanged)
    Q_PROPERTY(bool showStopDepth READ showStopDepth WRITE setShowStopDepth NOTIFY showStopDepthChanged)
    Q_PROPERTY(bool showStopTime READ showStopTime WRITE setShowStopTime NOTIFY showStopTimeChanged)
    Q_PROPERTY(Units::UnitSystem unitSystem READ unitSystem WRITE setUnitSystem NOTIFY unitSystemChanged)
    
    // CCR settings
    Q_PROPERTY(bool showPO2Cell1 READ showPO2Cell1 WRITE setShowPO2Cell1 NOTIFY showPO2Cell1Changed)
    Q_PROPERTY(bool showPO2Cell2 READ showPO2Cell2 WRITE setShowPO2Cell2 NOTIFY showPO2Cell2Changed)
    Q_PROPERTY(bool showPO2Cell3 READ showPO2Cell3 WRITE setShowPO2Cell3 NOTIFY showPO2Cell3Changed)
    Q_PROPERTY(bool showCompositePO2 READ showCompositePO2 WRITE setShowCompositePO2 NOTIFY showCompositePO2Changed)
    Q_PROPERTY(bool showCircuitMode READ showCircuitMode WRITE setShowCircuitMode NOTIFY showCircuitModeChanged)
    
    // Template directory
    Q_PROPERTY(QString templateDirectory READ templateDirectory WRITE setTemplateDirectory NOTIFY templateDirectoryChanged)

    // Active template (.utp file path)
    Q_PROPERTY(QString activeTemplatePath READ activeTemplatePath WRITE setActiveTemplatePath NOTIFY activeTemplatePathChanged)

    // What to do when a loaded template carries a profile color scheme:
    // "ask" (default), "always" (apply silently), "never"
    Q_PROPERTY(QString profileColorSchemePolicy READ profileColorSchemePolicy WRITE setProfileColorSchemePolicy NOTIFY profileColorSchemePolicyChanged)

    // The recently opened dives, newest first (recent/dives): the "Quick
    // import" list and the dive reopened at start-up. Opaque entries —
    // Config only round-trips them; recent_dives.h owns the fields and the
    // list rules.
    Q_PROPERTY(QVariantList recentDives READ recentDives WRITE setRecentDives NOTIFY recentDivesChanged)

    // Whether the dive opened last is reopened at application startup. The
    // recent-dives list is kept either way (Quick import, the Import menu).
    Q_PROPERTY(bool reopenLastDiveOnStartup READ reopenLastDiveOnStartup WRITE setReopenLastDiveOnStartup NOTIFY reopenLastDiveOnStartupChanged)

    // The colour dialog's "Recent" row: the colours picked last, newest
    // first, as "#rrggbb" names (see addRecentColor()).
    Q_PROPERTY(QStringList recentColors READ recentColors NOTIFY recentColorsChanged)

    // Whether to query GitHub for a newer version at application startup
    Q_PROPERTY(bool checkUpdatesOnStartup READ checkUpdatesOnStartup WRITE setCheckUpdatesOnStartup NOTIFY checkUpdatesOnStartupChanged)

    // Last app version whose "What's New" notes the user has seen (empty =
    // never). Compared against the running version at startup.
    Q_PROPERTY(QString whatsNewSeenVersion READ whatsNewSeenVersion WRITE setWhatsNewSeenVersion NOTIFY whatsNewSeenVersionChanged)

    // Appearance (Settings tab, persisted eagerly via persistNow). Stable
    // ids, never display names. uiLook: "unabara" (default) | "deepblue" |
    // "neutral"; uiColorScheme: "system" (default) | "light" | "dark".
    // Stored verbatim: an unknown id (e.g. a look from a newer build) is
    // kept as-is and its consumers fall back — the Theme singleton to
    // "unabara"/"system", main.cpp's OS colour-scheme hint to "system".
    Q_PROPERTY(QString uiLook READ uiLook WRITE setUiLook NOTIFY uiLookChanged)
    Q_PROPERTY(QString uiColorScheme READ uiColorScheme WRITE setUiColorScheme NOTIFY uiColorSchemeChanged)

    // True when no settings file existed at startup: a brand-new install,
    // which gets the first-run experience rather than an update diff.
    Q_PROPERTY(bool firstRun READ firstRun CONSTANT)

    // Export settings
    Q_PROPERTY(double frameRate READ frameRate WRITE setFrameRate NOTIFY frameRateChanged)

    // Video-export defaults (PR B3): codec id, quality tier
    // ("best"/"high"/"standard"/"small" — FFmpegArgs' tables; the tier
    // replaced the bitrate slider) and the overlay-only frame rate
    // (composited exports always use the clip's native rate). Dialog
    // settings — persisted eagerly via persistNow.
    Q_PROPERTY(QString videoCodec READ videoCodec WRITE setVideoCodec NOTIFY videoCodecChanged)
    Q_PROPERTY(QString videoQuality READ videoQuality WRITE setVideoQuality NOTIFY videoQualityChanged)
    Q_PROPERTY(double videoFrameRate READ videoFrameRate WRITE setVideoFrameRate NOTIFY videoFrameRateChanged)

    // FFmpeg executable override (Settings tab). Empty = auto-detect via
    // FFmpegProbe's discovery order. FfmpegInfo pushes this into FFmpegProbe
    // (which must not read Config itself — its discovery runs on worker
    // threads under a mutex).
    Q_PROPERTY(QString ffmpegPath READ ffmpegPath WRITE setFfmpegPath NOTIFY ffmpegPathChanged)

    // Dive profile settings
    Q_PROPERTY(QColor profileBackgroundColor READ profileBackgroundColor WRITE setProfileBackgroundColor NOTIFY profileBackgroundColorChanged)
    Q_PROPERTY(double profileBackgroundOpacity READ profileBackgroundOpacity WRITE setProfileBackgroundOpacity NOTIFY profileBackgroundOpacityChanged)
    Q_PROPERTY(QColor profileCurveColor READ profileCurveColor WRITE setProfileCurveColor NOTIFY profileCurveColorChanged)
    Q_PROPERTY(int profileCurveWidth READ profileCurveWidth WRITE setProfileCurveWidth NOTIFY profileCurveWidthChanged)
    Q_PROPERTY(QColor profileIndicatorColor READ profileIndicatorColor WRITE setProfileIndicatorColor NOTIFY profileIndicatorColorChanged)
    Q_PROPERTY(int profileIndicatorMode READ profileIndicatorMode WRITE setProfileIndicatorMode NOTIFY profileIndicatorModeChanged)
    Q_PROPERTY(int profileIndicatorRadius READ profileIndicatorRadius WRITE setProfileIndicatorRadius NOTIFY profileIndicatorRadiusChanged)
    Q_PROPERTY(int profilePulsePeriodMs READ profilePulsePeriodMs WRITE setProfilePulsePeriodMs NOTIFY profilePulsePeriodMsChanged)
    Q_PROPERTY(int profileOutputWidth READ profileOutputWidth WRITE setProfileOutputWidth NOTIFY profileOutputWidthChanged)
    Q_PROPERTY(int profileOutputHeight READ profileOutputHeight WRITE setProfileOutputHeight NOTIFY profileOutputHeightChanged)
    Q_PROPERTY(QColor profileDecoZoneColor READ profileDecoZoneColor WRITE setProfileDecoZoneColor NOTIFY profileDecoZoneColorChanged)
    Q_PROPERTY(double profileDecoZoneOpacity READ profileDecoZoneOpacity WRITE setProfileDecoZoneOpacity NOTIFY profileDecoZoneOpacityChanged)
    Q_PROPERTY(bool profileGridEnabled READ profileGridEnabled WRITE setProfileGridEnabled NOTIFY profileGridEnabledChanged)
    Q_PROPERTY(int profileGridDepthInterval READ profileGridDepthInterval WRITE setProfileGridDepthInterval NOTIFY profileGridDepthIntervalChanged)
    Q_PROPERTY(int profileGridTimeInterval READ profileGridTimeInterval WRITE setProfileGridTimeInterval NOTIFY profileGridTimeIntervalChanged)
    Q_PROPERTY(QColor profileGridColor READ profileGridColor WRITE setProfileGridColor NOTIFY profileGridColorChanged)
    Q_PROPERTY(double profileGridOpacity READ profileGridOpacity WRITE setProfileGridOpacity NOTIFY profileGridOpacityChanged)
    Q_PROPERTY(int profileGridLineWidth READ profileGridLineWidth WRITE setProfileGridLineWidth NOTIFY profileGridLineWidthChanged)
    Q_PROPERTY(bool profileGridShowLabels READ profileGridShowLabels WRITE setProfileGridShowLabels NOTIFY profileGridShowLabelsChanged)

public:
    static Config* instance();
    
    // General settings
    QString lastImportPath() const;
    void setLastImportPath(const QString &path);
    
    QString lastExportPath() const;
    void setLastExportPath(const QString &path);
    
    // Overlay settings
    QString templatePath() const;
    void setTemplatePath(const QString &path);
    
    QFont font() const;
    void setFont(const QFont &font);
    
    QColor labelColor() const;
    void setLabelColor(const QColor &color);
    QColor valueColor() const;
    void setValueColor(const QColor &color);

    double backgroundOpacity() const;
    void setBackgroundOpacity(double opacity);

    bool showDepth() const;
    void setShowDepth(bool show);
    
    bool showTemperature() const;
    void setShowTemperature(bool show);
    
    bool showNDL() const;
    void setShowNDL(bool show);
    
    bool showPressure() const;
    void setShowPressure(bool show);
    
    bool showTime() const;
    void setShowTime(bool show);

    bool showCNS() const;
    void setShowCNS(bool show);
    bool showMeanDepth() const;
    void setShowMeanDepth(bool show);
    bool showMaxDepth() const;
    void setShowMaxDepth(bool show);
    bool showGas() const;
    void setShowGas(bool show);
    bool showTTS() const;
    void setShowTTS(bool show);
    bool showStopDepth() const;
    void setShowStopDepth(bool show);
    bool showStopTime() const;
    void setShowStopTime(bool show);

    Units::UnitSystem unitSystem() const;
    void setUnitSystem(Units::UnitSystem system);
    
    // CCR settings
    bool showPO2Cell1() const;
    void setShowPO2Cell1(bool show);
    
    bool showPO2Cell2() const;
    void setShowPO2Cell2(bool show);
    
    bool showPO2Cell3() const;
    void setShowPO2Cell3(bool show);
    
    bool showCompositePO2() const;
    void setShowCompositePO2(bool show);

    bool showCircuitMode() const;
    void setShowCircuitMode(bool show);

    // Template directory
    QString templateDirectory() const;
    void setTemplateDirectory(const QString &path);

    // Active template
    QString activeTemplatePath() const;
    void setActiveTemplatePath(const QString &path);

    // Profile color scheme policy
    QString profileColorSchemePolicy() const;
    void setProfileColorSchemePolicy(const QString &policy);

    // Update check at startup
    bool checkUpdatesOnStartup() const;
    void setCheckUpdatesOnStartup(bool check);

    // Reopen the last dive at startup
    bool reopenLastDiveOnStartup() const;
    void setReopenLastDiveOnStartup(bool reopen);

    // Recently picked colours (the colour dialog's "Recent" row): at most
    // kMaxRecentColors opaque "#rrggbb" names, newest first, each once.
    // addRecentColor() puts a colour in front (its alpha dropped; an
    // invalid colour is ignored) and writes the key at once, alone.
    static constexpr int kMaxRecentColors = 8;
    QStringList recentColors() const { return m_recentColors; }
    Q_INVOKABLE void addRecentColor(const QColor &color);
    // A stored list made valid: colours only, as "#rrggbb", each once,
    // kMaxRecentColors at most.
    static QStringList cleanRecentColors(const QStringList &stored);

    // Appearance
    QString uiLook() const;
    void setUiLook(const QString &look);
    QString uiColorScheme() const;
    void setUiColorScheme(const QString &scheme);

    // "What's New" tracking
    QString whatsNewSeenVersion() const;
    void setWhatsNewSeenVersion(const QString &version);
    bool firstRun() const;

    // Export settings
    double frameRate() const;
    void setFrameRate(double fps);

    QString ffmpegPath() const;
    void setFfmpegPath(const QString &path);

    QString videoCodec() const;
    void setVideoCodec(const QString &codec);
    QString videoQuality() const;
    void setVideoQuality(const QString &quality);
    double videoFrameRate() const;
    void setVideoFrameRate(double fps);

    // Dive profile settings
    QColor profileBackgroundColor() const;
    void setProfileBackgroundColor(const QColor& color);

    double profileBackgroundOpacity() const;
    void setProfileBackgroundOpacity(double opacity);

    QColor profileCurveColor() const;
    void setProfileCurveColor(const QColor& color);

    int profileCurveWidth() const;
    void setProfileCurveWidth(int width);

    QColor profileIndicatorColor() const;
    void setProfileIndicatorColor(const QColor& color);

    int profileIndicatorMode() const;
    void setProfileIndicatorMode(int mode);

    int profileIndicatorRadius() const;
    void setProfileIndicatorRadius(int radius);

    int profilePulsePeriodMs() const;
    void setProfilePulsePeriodMs(int periodMs);

    int profileOutputWidth() const;
    void setProfileOutputWidth(int w);

    int profileOutputHeight() const;
    void setProfileOutputHeight(int h);

    QColor profileDecoZoneColor() const;
    void setProfileDecoZoneColor(const QColor& color);

    double profileDecoZoneOpacity() const;
    void setProfileDecoZoneOpacity(double opacity);

    bool profileGridEnabled() const;
    void setProfileGridEnabled(bool enabled);

    int profileGridDepthInterval() const;
    void setProfileGridDepthInterval(int interval);

    int profileGridTimeInterval() const;
    void setProfileGridTimeInterval(int seconds);

    QColor profileGridColor() const;
    void setProfileGridColor(const QColor& color);

    double profileGridOpacity() const;
    void setProfileGridOpacity(double opacity);

    int profileGridLineWidth() const;
    void setProfileGridLineWidth(int width);

    bool profileGridShowLabels() const;
    void setProfileGridShowLabels(bool show);

    // Save configuration to disk
    void saveConfig();

    // Camera pairing persistence
    Q_INVOKABLE QStringList cameraPairingNames() const;
    Q_INVOKABLE void addOrUpdateCameraPairing(const QString &name, double calibrationConstant);
    Q_INVOKABLE void removeCameraPairing(const QString &name);
    Q_INVOKABLE double cameraCalibrationConstant(const QString &name) const;

    // Per-video overlay layout persistence. Returns the saved layout for
    // `videoPath`, falling back to the last-used layout if none is saved
    // (so a fresh video inherits the user's most recent placement).
    Q_INVOKABLE QVariantMap videoOverlayLayout(const QString &videoPath) const;
    // Saves the layout for `videoPath` AND replaces the last-used layout
    // so the next opened video without a saved layout inherits it.
    Q_INVOKABLE void setVideoOverlayLayout(const QString &videoPath,
                                           const QVariantMap &layout);

    // Raw layout-blob access for the clip model's ClipSessionStore adapter
    // (follow-up F). video/overlayLayouts holds two key kinds side by side:
    // absolute clip paths (legacy + still written) and dive x resolution
    // bucket keys built by ClipListModel::overlayBucketKey(). Config does
    // not interpret keys — it only round-trips the map. C++-only.
    //  - storedVideoOverlayLayout: the entry for `key`, or an EMPTY map when
    //    none is stored (no last-used fallback — the caller needs to tell
    //    "absent" from "fell back").
    //  - lastVideoOverlayLayout: the last-used layout (defaults if none).
    //  - setVideoOverlayLayoutEntries: stores `layout` under every key in
    //    one targeted write of the blob (+ one sync); updateLastUsed also
    //    replaces the last-used layout (a user edit does, a bucket seed
    //    does not).
    QVariantMap storedVideoOverlayLayout(const QString &key) const;
    QVariantMap lastVideoOverlayLayout() const;
    void setVideoOverlayLayoutEntries(const QStringList &keys,
                                      const QVariantMap &layout,
                                      bool updateLastUsed);

    // Per-clip persistent state (video/clipStates), keyed by absolute clip
    // path: the subset ClipListModel::persistentClipState() produces
    // (displayName, syncOffset, syncSource, enabled, colorGrade). C++-only
    // (main.cpp's ClipSessionStore adapter) — the clip model, not QML, is
    // the consumer, so these are plain methods, not Q_INVOKABLE. Returns an
    // empty map when nothing is stored (no last-used fallback — a clip
    // either has saved state or it doesn't).
    QVariantMap clipState(const QString &path) const;
    void setClipState(const QString &path, const QVariantMap &state);

    // Per-dive clip sessions (video/diveSessions), keyed by the dive-start
    // epoch seconds as a string: {clipPaths (ordered), activePath,
    // gapPolicy}. Same write-through pattern as the clip states.
    QVariantMap diveSession(const QString &diveKey) const;
    void setDiveSession(const QString &diveKey, const QVariantMap &session);

    // Recently opened dives (see the recentDives property). Written at
    // once: the list must survive a session that does not end cleanly.
    QVariantList recentDives() const { return m_recentDives; }
    void setRecentDives(const QVariantList &dives);

    // Inspector section expand/collapse persistence, keyed by a stable
    // section id (e.g. "overlay_template"). `defaultExpanded` is returned
    // for a section that was never toggled, so each QML section declares
    // its own first-run default. Keys must not contain '/' (QSettings
    // treats it as a group separator).
    Q_INVOKABLE bool sectionExpanded(const QString &key, bool defaultExpanded) const;
    Q_INVOKABLE void setSectionExpanded(const QString &key, bool expanded);

signals:
    void lastImportPathChanged();
    void lastExportPathChanged();
    void templatePathChanged();
    void fontChanged();
    void labelColorChanged();
    void valueColorChanged();
    void backgroundOpacityChanged();
    void showDepthChanged();
    void showTemperatureChanged();
    void showNDLChanged();
    void showPressureChanged();
    void showTimeChanged();
    void showCNSChanged();
    void showMeanDepthChanged();
    void showMaxDepthChanged();
    void showGasChanged();
    void showTTSChanged();
    void showStopDepthChanged();
    void showStopTimeChanged();
    void unitSystemChanged();
    void frameRateChanged();
    void ffmpegPathChanged();
    void videoCodecChanged();
    void videoQualityChanged();
    void videoFrameRateChanged();
    void templateDirectoryChanged();
    void activeTemplatePathChanged();
    void profileColorSchemePolicyChanged();
    void checkUpdatesOnStartupChanged();
    void reopenLastDiveOnStartupChanged();
    void recentColorsChanged();
    void recentDivesChanged();
    void whatsNewSeenVersionChanged();
    void uiLookChanged();
    void uiColorSchemeChanged();

    // CCR signals
    void showPO2Cell1Changed();
    void showPO2Cell2Changed();
    void showPO2Cell3Changed();
    void showCompositePO2Changed();
    void showCircuitModeChanged();

    void cameraPairingsChanged();

    void videoOverlayLayoutChanged(const QString &videoPath);

    // Profile signals
    void profileBackgroundColorChanged();
    void profileBackgroundOpacityChanged();
    void profileCurveColorChanged();
    void profileCurveWidthChanged();
    void profileIndicatorColorChanged();
    void profileIndicatorModeChanged();
    void profileIndicatorRadiusChanged();
    void profilePulsePeriodMsChanged();
    void profileOutputWidthChanged();
    void profileOutputHeightChanged();
    void profileDecoZoneColorChanged();
    void profileDecoZoneOpacityChanged();
    void profileGridEnabledChanged();
    void profileGridDepthIntervalChanged();
    void profileGridTimeIntervalChanged();
    void profileGridColorChanged();
    void profileGridOpacityChanged();
    void profileGridLineWidthChanged();
    void profileGridShowLabelsChanged();

private:
    explicit Config(QObject *parent = nullptr);
    ~Config();
    
    // Singleton instance
    static Config* s_instance;
    
    // Settings storage
    QSettings m_settings;
    
    // Cache for settings
    QString m_lastImportPath;
    QString m_lastExportPath;
    QString m_templatePath;
    QFont m_font;
    QColor m_labelColor;
    QColor m_valueColor;
    double m_backgroundOpacity;
    bool m_showDepth;
    bool m_showTemperature;
    bool m_showNDL;
    bool m_showPressure;
    bool m_showTime;
    bool m_showCNS;
    bool m_showMeanDepth;
    bool m_showMaxDepth;
    bool m_showGas;
    bool m_showTTS;
    bool m_showStopDepth;
    bool m_showStopTime;
    Units::UnitSystem m_unitSystem;
    double m_frameRate;
    QString m_ffmpegPath;  // empty = auto-detect (default-constructed; loadConfig() fills it)
    QString m_videoCodec;
    QString m_videoQuality;
    double m_videoFrameRate;
    QString m_uiLook;
    QString m_uiColorScheme;
    QString m_templateDirectory;
    QString m_activeTemplatePath;
    QString m_profileColorSchemePolicy;
    bool m_checkUpdatesOnStartup;
    bool m_reopenLastDiveOnStartup = true;
    QStringList m_recentColors;
    QString m_whatsNewSeenVersion;
    bool m_firstRun = false;
    
    // CCR settings
    bool m_showPO2Cell1;
    bool m_showPO2Cell2;
    bool m_showPO2Cell3;
    bool m_showCompositePO2;
    bool m_showCircuitMode;

    // Profile settings
    QColor m_profileBackgroundColor;
    double m_profileBackgroundOpacity;
    QColor m_profileCurveColor;
    int m_profileCurveWidth;
    QColor m_profileIndicatorColor;
    int m_profileIndicatorMode;
    int m_profileIndicatorRadius;
    int m_profilePulsePeriodMs;
    int m_profileOutputWidth;
    int m_profileOutputHeight;
    QColor m_profileDecoZoneColor;
    double m_profileDecoZoneOpacity;
    bool m_profileGridEnabled;
    int m_profileGridDepthInterval;
    int m_profileGridTimeInterval;
    QColor m_profileGridColor;
    double m_profileGridOpacity;
    int m_profileGridLineWidth;
    bool m_profileGridShowLabels;

    // Camera pairings: maps camera name -> calibration constant (seconds)
    QMap<QString, double> m_cameraPairings;

    // Per-video overlay layouts, keyed by absolute video path.
    QHash<QString, VideoOverlayLayout> m_videoOverlayLayouts;
    // Per-clip persistent state and per-dive clip sessions (PR A3). Kept
    // as opaque QVariantMaps: Config only round-trips them; the field
    // lists live with ClipListModel/VideoClip.
    QHash<QString, QVariantMap> m_clipStates;
    QHash<QString, QVariantMap> m_diveSessions;
    QVariantList m_recentDives;
    QHash<QString, bool> m_sectionExpanded;
    // Layout to seed a new video that has no saved entry yet.
    VideoOverlayLayout m_lastUsedVideoOverlayLayout;

    // Load configuration from disk
    void loadConfig();

    // Eager persistence for Settings-tab / dialog-driven setters: write the
    // one key that changed and sync, instead of a full saveConfig() — a full
    // rewrite per keystroke (frame-rate spinner arrows) would also flush
    // unrelated in-memory state early, e.g. the section-collapse states that
    // deliberately wait for the exit hook.
    void persistNow(const QString &key, const QVariant &value);
    // Serialization shared by saveConfig() and the eager JSON-blob setters
    // (camera pairings, per-video overlay layouts). No sync of their own.
    void writeVideoOverlayLayouts();
    void writeCameraPairings();
    void writeClipStates();
    void writeDiveSessions();
    void writeRecentDives();
};

#endif // CONFIG_H
