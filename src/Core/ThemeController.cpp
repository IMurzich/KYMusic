#include "ThemeController.h"

#if defined(HAVE_KF6_COLORSCHEME)
#include <KColorScheme>
#include <KColorSchemeManager>
#endif
#include <QGuiApplication>
#include <QPalette>
#include "AppConfig.h"

ThemeController::ThemeController(QObject *parent) : QObject(parent) {
#if defined(HAVE_KF6_COLORSCHEME)
  m_schemeManager = new KColorSchemeManager(this);
#endif

  m_themeMode =
      AppConfig::read<QString>(QStringLiteral("theme/mode"), QStringLiteral("system"));
  m_manualDark = AppConfig::read<bool>(QStringLiteral("theme/dark"), false);

  reloadColors();

  if (qApp) {
    connect(qApp, &QGuiApplication::paletteChanged, this, [this](const QPalette &) {
      reloadColors();
    });
  }
}

ThemeController::~ThemeController() = default;

QString ThemeController::themeMode() const {
  return QStringLiteral("system");
}

bool ThemeController::isSystemTheme() const {
  return true;
}

bool ThemeController::darkTheme() const {
  // В системной теме KDE Plasma режим определяется по яркости фона окна
  return m_systemWindowBackground.lightnessF() < 0.5;
}

void ThemeController::setThemeMode(const QString &mode) {
  Q_UNUSED(mode);
  m_themeMode = QStringLiteral("system");
  emit themeModeChanged();
  emit darkThemeChanged();
  emit paletteChanged();
}

void ThemeController::setDarkTheme(bool dark) {
  Q_UNUSED(dark);
  // Приложение управляется системными настройками KDE Plasma
  emit darkThemeChanged();
}

void ThemeController::reloadColors() {
#if defined(HAVE_KF6_COLORSCHEME)
  KColorScheme windowScheme(QPalette::Active, KColorScheme::Window);
  KColorScheme viewScheme(QPalette::Active, KColorScheme::View);
  KColorScheme buttonScheme(QPalette::Active, KColorScheme::Button);
  KColorScheme selectionScheme(QPalette::Active, KColorScheme::Selection);

  m_systemWindowBackground = windowScheme.background().color();
  m_systemViewBackground = viewScheme.background().color();
  m_systemAlternateBackground = viewScheme.background(KColorScheme::AlternateBackground).color();
  m_systemTextColor = viewScheme.foreground().color();
  m_systemSubtextColor = viewScheme.foreground(KColorScheme::InactiveText).color();
  m_systemHighlightColor = selectionScheme.background().color();
  m_systemHighlightedTextColor = selectionScheme.foreground().color();
  m_systemBorderColor = windowScheme.shade(KColorScheme::MidShade);
  m_systemDividerColor = windowScheme.shade(KColorScheme::MidShade);
  m_systemButtonBackground = buttonScheme.background().color();
  m_systemButtonText = buttonScheme.foreground().color();
#else
  const QPalette palette = QGuiApplication::palette();
  m_systemWindowBackground = palette.color(QPalette::Active, QPalette::Window);
  m_systemViewBackground = palette.color(QPalette::Active, QPalette::Base);
  m_systemAlternateBackground = palette.color(QPalette::Active, QPalette::AlternateBase);
  m_systemTextColor = palette.color(QPalette::Active, QPalette::WindowText);
  m_systemSubtextColor = palette.color(QPalette::Active, QPalette::PlaceholderText);
  m_systemHighlightColor = palette.color(QPalette::Active, QPalette::Highlight);
  m_systemHighlightedTextColor = palette.color(QPalette::Active, QPalette::HighlightedText);
  m_systemBorderColor = palette.color(QPalette::Active, QPalette::Mid);
  m_systemDividerColor = palette.color(QPalette::Active, QPalette::Mid);
  m_systemButtonBackground = palette.color(QPalette::Active, QPalette::Button);
  m_systemButtonText = palette.color(QPalette::Active, QPalette::ButtonText);
#endif

  QColor hover = m_systemHighlightColor;
  hover.setAlpha(45);
  m_systemHoverColor = hover;

  emit paletteChanged();
  emit darkThemeChanged();
}

QColor ThemeController::systemWindowBackground() const { return m_systemWindowBackground; }
QColor ThemeController::systemViewBackground() const { return m_systemViewBackground; }
QColor ThemeController::systemAlternateBackground() const { return m_systemAlternateBackground; }
QColor ThemeController::systemTextColor() const { return m_systemTextColor; }
QColor ThemeController::systemSubtextColor() const { return m_systemSubtextColor; }
QColor ThemeController::systemHighlightColor() const { return m_systemHighlightColor; }
QColor ThemeController::systemHighlightedTextColor() const { return m_systemHighlightedTextColor; }
QColor ThemeController::systemHoverColor() const { return m_systemHoverColor; }
QColor ThemeController::systemBorderColor() const { return m_systemBorderColor; }
QColor ThemeController::systemDividerColor() const { return m_systemDividerColor; }
QColor ThemeController::systemButtonBackground() const { return m_systemButtonBackground; }
QColor ThemeController::systemButtonText() const { return m_systemButtonText; }
