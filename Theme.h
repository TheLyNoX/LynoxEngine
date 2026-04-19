#pragma once

#include <QColor>
#include <QString>

// ─────────────────────────────────────────────
//  Dark-mode colour palette
// ─────────────────────────────────────────────
namespace Theme {

// Background
inline constexpr QColor BG           { 0x12, 0x12, 0x1a };
inline constexpr QColor GRID_MINOR   { 0x22, 0x22, 0x30 };
inline constexpr QColor GRID_MAJOR   { 0x2e, 0x2e, 0x44 };
inline constexpr QColor GRID_ORIGIN  { 0x44, 0x44, 0x66 };

// Nodes
inline constexpr QColor NODE_DEFAULT { 0x2a, 0x2a, 0x3e };
inline constexpr QColor NODE_BORDER  { 0x55, 0x55, 0x88 };
inline constexpr QColor NODE_SELECTED{ 0x00, 0xbc, 0xd4 };
inline constexpr QColor NODE_TEXT    { 0xe8, 0xe8, 0xff };
inline constexpr QColor NODE_SHADOW  { 0x00, 0x00, 0x00, 120 };

// Pins
inline constexpr QColor PIN_IDLE     { 0x66, 0x66, 0x99 };
inline constexpr QColor PIN_ACTIVE   { 0x00, 0xe6, 0x76 };
inline constexpr QColor PIN_HOVER    { 0xff, 0xd7, 0x00 };
inline constexpr QColor PIN_SNAP     { 0x00, 0xff, 0xcc };  // snap-to-pin highlight

// Wires
inline constexpr QColor WIRE_OFF     { 0x44, 0x44, 0x66 };
inline constexpr QColor WIRE_ON      { 0x00, 0xe6, 0x76 };
inline constexpr QColor WIRE_TEMP    { 0xff, 0xd7, 0x00 };

// Selection rect
inline constexpr QColor SEL_FILL     { 0x00, 0xbc, 0xd4, 30 };
inline constexpr QColor SEL_BORDER   { 0x00, 0xbc, 0xd4 };

// Sidebar / panels
inline constexpr QColor PANEL_BG     { 0x1a, 0x1a, 0x28 };
inline constexpr QColor PANEL_BORDER { 0x33, 0x33, 0x55 };
inline constexpr QColor ITEM_HOVER   { 0x2c, 0x2c, 0x44 };
inline constexpr QColor ITEM_SELECTED{ 0x1a, 0x52, 0x6b };
inline constexpr QColor ACCENT       { 0x00, 0xbc, 0xd4 };
inline constexpr QColor ACCENT2      { 0x9b, 0x59, 0xb6 };

// Text
inline constexpr QColor TEXT_PRIMARY { 0xe8, 0xe8, 0xff };
inline constexpr QColor TEXT_MUTED   { 0x88, 0x88, 0xaa };

// ─────────────────────────────────────────────
//  App-wide stylesheet — couvre TOUTE l'interface
// ─────────────────────────────────────────────
inline QString appStyleSheet() {
    return R"(

/* ═══════════════════════════════════════════
   BASE
═══════════════════════════════════════════ */
QWidget {
    background-color: #12121a;
    color: #e8e8ff;
    font-family: "Segoe UI", "SF Pro Display", "Inter", sans-serif;
    font-size: 13px;
}

/* ═══════════════════════════════════════════
   FENETRE PRINCIPALE
═══════════════════════════════════════════ */
QMainWindow {
    background-color: #12121a;
}
QMainWindow::separator {
    background: #333355;
    width: 1px;
    height: 1px;
}

/* ═══════════════════════════════════════════
   MENU BAR
═══════════════════════════════════════════ */
QMenuBar {
    background-color: #1a1a28;
    border-bottom: 1px solid #333355;
    padding: 2px 4px;
    color: #e8e8ff;
}
QMenuBar::item {
    padding: 5px 14px;
    border-radius: 5px;
    color: #e8e8ff;
    background: transparent;
}
QMenuBar::item:selected, QMenuBar::item:pressed {
    background-color: #2c2c44;
    color: #00bcd4;
}

/* ═══════════════════════════════════════════
   MENUS CONTEXTUELS / POPUPS
═══════════════════════════════════════════ */
QMenu {
    background-color: #1e1e2e;
    border: 1px solid #333355;
    border-radius: 8px;
    padding: 5px;
    color: #e8e8ff;
}
QMenu::item {
    padding: 7px 28px 7px 14px;
    border-radius: 5px;
    color: #e8e8ff;
    background: transparent;
}
QMenu::item:selected {
    background-color: #1a526b;
    color: #00bcd4;
}
QMenu::item:disabled {
    color: #555577;
}
QMenu::separator {
    height: 1px;
    background: #333355;
    margin: 4px 8px;
}
QMenu::indicator {
    width: 14px;
    height: 14px;
}

/* ═══════════════════════════════════════════
   TOOLBAR
═══════════════════════════════════════════ */
QToolBar {
    background-color: #1a1a28;
    border-bottom: 1px solid #333355;
    spacing: 4px;
    padding: 3px 6px;
}
QToolBar::separator {
    background: #333355;
    width: 1px;
    margin: 4px 2px;
}
QToolButton {
    background: transparent;
    border: 1px solid transparent;
    border-radius: 5px;
    padding: 4px 8px;
    color: #e8e8ff;
}
QToolButton:hover {
    background-color: #2c2c44;
    border-color: #333355;
}
QToolButton:pressed, QToolButton:checked {
    background-color: #1a526b;
    border-color: #00bcd4;
    color: #00bcd4;
}

/* ═══════════════════════════════════════════
   ONGLETS (TABS)
═══════════════════════════════════════════ */
QTabWidget::pane {
    border: 1px solid #333355;
    border-top: none;
    background-color: #12121a;
}
QTabWidget::tab-bar {
    alignment: left;
}
QTabBar {
    background-color: #1a1a28;
}
QTabBar::tab {
    background-color: #1a1a28;
    border: 1px solid #333355;
    border-bottom: none;
    padding: 7px 18px;
    border-top-left-radius: 6px;
    border-top-right-radius: 6px;
    margin-right: 2px;
    color: #8888aa;
    min-width: 80px;
}
QTabBar::tab:selected {
    background-color: #12121a;
    color: #00bcd4;
    border-bottom: 2px solid #00bcd4;
    font-weight: 600;
}
QTabBar::tab:hover:!selected {
    background-color: #252538;
    color: #e8e8ff;
}
QTabBar::close-button {
    subcontrol-position: right;
    border-radius: 3px;
}
QTabBar::close-button:hover {
    background-color: #4a1a1a;
}

/* ═══════════════════════════════════════════
   DIALOGUES
═══════════════════════════════════════════ */
QDialog {
    background-color: #1a1a28;
    border: 1px solid #333355;
    border-radius: 10px;
}

/* ═══════════════════════════════════════════
   BOUTONS
═══════════════════════════════════════════ */
QPushButton {
    background-color: #2a2a3e;
    border: 1px solid #333355;
    border-radius: 7px;
    padding: 7px 16px;
    color: #e8e8ff;
    font-weight: 500;
    outline: none;
}
QPushButton:hover {
    background-color: #333355;
    border-color: #00bcd4;
    color: #00bcd4;
}
QPushButton:pressed {
    background-color: #1a526b;
    border-color: #00bcd4;
}
QPushButton:disabled {
    background-color: #1e1e2c;
    color: #555577;
    border-color: #2a2a40;
}
QPushButton#primaryBtn {
    background-color: #1a526b;
    border-color: #00bcd4;
    color: #00bcd4;
    font-weight: 600;
}
QPushButton#primaryBtn:hover {
    background-color: #00bcd4;
    color: #12121a;
}

/* ═══════════════════════════════════════════
   CHAMPS DE SAISIE
═══════════════════════════════════════════ */
QLineEdit {
    background-color: #22223a;
    border: 1px solid #333355;
    border-radius: 7px;
    padding: 6px 11px;
    color: #e8e8ff;
    selection-background-color: #1a526b;
    selection-color: #e8e8ff;
}
QLineEdit:focus {
    border-color: #00bcd4;
    background-color: #25253f;
}
QLineEdit:disabled {
    color: #555577;
    background-color: #1e1e2c;
}
QLineEdit::placeholder {
    color: #555577;
}

QSpinBox, QDoubleSpinBox {
    background-color: #22223a;
    border: 1px solid #333355;
    border-radius: 7px;
    padding: 5px 10px;
    color: #e8e8ff;
    selection-background-color: #1a526b;
}
QSpinBox:focus, QDoubleSpinBox:focus {
    border-color: #00bcd4;
}
QSpinBox::up-button, QSpinBox::down-button,
QDoubleSpinBox::up-button, QDoubleSpinBox::down-button {
    background-color: #2a2a44;
    border: none;
    width: 18px;
    border-radius: 3px;
}
QSpinBox::up-button:hover, QSpinBox::down-button:hover,
QDoubleSpinBox::up-button:hover, QDoubleSpinBox::down-button:hover {
    background-color: #1a526b;
}

QTextEdit, QPlainTextEdit {
    background-color: #22223a;
    border: 1px solid #333355;
    border-radius: 7px;
    padding: 6px;
    color: #e8e8ff;
    selection-background-color: #1a526b;
}
QTextEdit:focus, QPlainTextEdit:focus {
    border-color: #00bcd4;
}

/* ═══════════════════════════════════════════
   COMBO BOX
═══════════════════════════════════════════ */
QComboBox {
    background-color: #22223a;
    border: 1px solid #333355;
    border-radius: 7px;
    padding: 5px 10px;
    color: #e8e8ff;
    min-width: 80px;
}
QComboBox:focus {
    border-color: #00bcd4;
}
QComboBox:hover {
    border-color: #555577;
}
QComboBox::drop-down {
    border: none;
    width: 22px;
    subcontrol-origin: padding;
    subcontrol-position: top right;
}
QComboBox::down-arrow {
    image: none;
    border-left: 4px solid transparent;
    border-right: 4px solid transparent;
    border-top: 5px solid #8888aa;
    width: 0;
    height: 0;
    margin-right: 6px;
}
QComboBox QAbstractItemView {
    background-color: #1e1e2e;
    border: 1px solid #333355;
    border-radius: 7px;
    selection-background-color: #1a526b;
    selection-color: #00bcd4;
    color: #e8e8ff;
    outline: none;
    padding: 4px;
}
QComboBox QAbstractItemView::item {
    padding: 5px 10px;
    border-radius: 4px;
    min-height: 22px;
}
QComboBox QAbstractItemView::item:hover {
    background-color: #2c2c44;
}

/* ═══════════════════════════════════════════
   CHECKBOXES & RADIO BUTTONS
═══════════════════════════════════════════ */
QCheckBox {
    color: #e8e8ff;
    spacing: 8px;
}
QCheckBox::indicator {
    width: 16px;
    height: 16px;
    border: 1px solid #333355;
    border-radius: 4px;
    background-color: #22223a;
}
QCheckBox::indicator:hover {
    border-color: #00bcd4;
}
QCheckBox::indicator:checked {
    background-color: #00bcd4;
    border-color: #00bcd4;
}
QCheckBox::indicator:checked:hover {
    background-color: #00d4ee;
}

QRadioButton {
    color: #e8e8ff;
    spacing: 8px;
}
QRadioButton::indicator {
    width: 16px;
    height: 16px;
    border: 1px solid #333355;
    border-radius: 8px;
    background-color: #22223a;
}
QRadioButton::indicator:hover {
    border-color: #00bcd4;
}
QRadioButton::indicator:checked {
    background-color: #00bcd4;
    border-color: #00bcd4;
}

/* ═══════════════════════════════════════════
   LABELS
═══════════════════════════════════════════ */
QLabel {
    color: #8888aa;
    font-size: 11px;
    font-weight: 600;
    text-transform: uppercase;
    background: transparent;
}
/* Labels de titre (overridden inline via setStyleSheet) */

/* ═══════════════════════════════════════════
   TREE / LIST WIDGETS
═══════════════════════════════════════════ */
QTreeWidget, QListWidget, QTreeView, QListView {
    background-color: #1a1a28;
    border: none;
    color: #e8e8ff;
    outline: none;
    alternate-background-color: #1d1d2c;
}
QTreeWidget::item, QListWidget::item,
QTreeView::item, QListView::item {
    padding: 4px 6px;
    border-radius: 4px;
    color: #e8e8ff;
}
QTreeWidget::item:hover, QListWidget::item:hover,
QTreeView::item:hover, QListView::item:hover {
    background-color: #2c2c44;
}
QTreeWidget::item:selected, QListWidget::item:selected,
QTreeView::item:selected, QListView::item:selected {
    background-color: #1a526b;
    color: #00bcd4;
}
QTreeWidget::branch, QTreeView::branch {
    background-color: #1a1a28;
}
QTreeWidget::branch:has-children:!has-siblings:closed,
QTreeWidget::branch:closed:has-children:has-siblings,
QTreeView::branch:has-children:!has-siblings:closed,
QTreeView::branch:closed:has-children:has-siblings {
    border-image: none;
    background: #1a1a28;
}

/* Header des QTableWidget/QTreeWidget */
QHeaderView {
    background-color: #1a1a28;
    border: none;
}
QHeaderView::section {
    background-color: #222235;
    color: #8888aa;
    border: none;
    border-bottom: 1px solid #333355;
    padding: 5px 8px;
    font-size: 11px;
    font-weight: 600;
    text-transform: uppercase;
    letter-spacing: 0.5px;
}
QHeaderView::section:hover {
    background-color: #2c2c44;
    color: #e8e8ff;
}

/* ═══════════════════════════════════════════
   SCROLLBARS
═══════════════════════════════════════════ */
QScrollBar:vertical {
    background: #1a1a28;
    width: 8px;
    border-radius: 4px;
    margin: 0;
}
QScrollBar::handle:vertical {
    background: #333355;
    border-radius: 4px;
    min-height: 24px;
}
QScrollBar::handle:vertical:hover { background: #00bcd4; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }

QScrollBar:horizontal {
    background: #1a1a28;
    height: 8px;
    border-radius: 4px;
    margin: 0;
}
QScrollBar::handle:horizontal {
    background: #333355;
    border-radius: 4px;
    min-width: 24px;
}
QScrollBar::handle:horizontal:hover { background: #00bcd4; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }

/* ═══════════════════════════════════════════
   SPLITTER
═══════════════════════════════════════════ */
QSplitter::handle {
    background-color: #333355;
    width: 1px;
    height: 1px;
}
QSplitter::handle:hover {
    background-color: #00bcd4;
}

/* ═══════════════════════════════════════════
   STATUS BAR
═══════════════════════════════════════════ */
QStatusBar {
    background-color: #1a1a28;
    border-top: 1px solid #333355;
    color: #8888aa;
    font-size: 11px;
}
QStatusBar::item {
    border: none;
}

/* ═══════════════════════════════════════════
   TOOLTIP
═══════════════════════════════════════════ */
QToolTip {
    background-color: #2a2a3e;
    border: 1px solid #333355;
    color: #e8e8ff;
    border-radius: 5px;
    padding: 5px 10px;
    font-size: 12px;
}

/* ═══════════════════════════════════════════
   MESSAGE BOX
═══════════════════════════════════════════ */
QMessageBox {
    background-color: #1a1a28;
}
QMessageBox QLabel {
    color: #e8e8ff;
    font-size: 13px;
    text-transform: none;
    letter-spacing: 0;
    font-weight: normal;
}
QMessageBox QPushButton {
    min-width: 80px;
}

/* ═══════════════════════════════════════════
   INPUT DIALOG
═══════════════════════════════════════════ */
QInputDialog {
    background-color: #1a1a28;
}
QInputDialog QLabel {
    color: #e8e8ff;
    text-transform: none;
    letter-spacing: 0;
    font-weight: normal;
    font-size: 13px;
}

/* ═══════════════════════════════════════════
   COLOR DIALOG
═══════════════════════════════════════════ */
QColorDialog {
    background-color: #1a1a28;
}
QColorDialog QAbstractButton {
    background-color: #2a2a3e;
    border: 1px solid #333355;
    border-radius: 5px;
    padding: 5px 12px;
    color: #e8e8ff;
}

/* ═══════════════════════════════════════════
   DIALOG BUTTON BOX
═══════════════════════════════════════════ */
QDialogButtonBox QPushButton {
    min-width: 90px;
}

/* ═══════════════════════════════════════════
   FRAME / GROUPBOX
═══════════════════════════════════════════ */
QFrame[frameShape="4"], QFrame[frameShape="5"] {
    border: none;
    border-top: 1px solid #333355;
    background: transparent;
}
QGroupBox {
    border: 1px solid #333355;
    border-radius: 8px;
    margin-top: 12px;
    padding-top: 8px;
    color: #8888aa;
    font-size: 11px;
    font-weight: 600;
    text-transform: uppercase;
    letter-spacing: 0.5px;
}
QGroupBox::title {
    subcontrol-origin: margin;
    subcontrol-position: top left;
    left: 10px;
    top: -1px;
    padding: 0 4px;
    background-color: #1a1a28;
}

/* ═══════════════════════════════════════════
   PROGRESS BAR
═══════════════════════════════════════════ */
QProgressBar {
    background-color: #22223a;
    border: 1px solid #333355;
    border-radius: 5px;
    color: #e8e8ff;
    text-align: center;
    height: 12px;
}
QProgressBar::chunk {
    background-color: #00bcd4;
    border-radius: 4px;
}

/* ═══════════════════════════════════════════
   SLIDER
═══════════════════════════════════════════ */
QSlider::groove:horizontal {
    background: #22223a;
    height: 4px;
    border-radius: 2px;
}
QSlider::handle:horizontal {
    background: #00bcd4;
    width: 14px;
    height: 14px;
    border-radius: 7px;
    margin: -5px 0;
}
QSlider::sub-page:horizontal {
    background: #00bcd4;
    border-radius: 2px;
}

/* ═══════════════════════════════════════════
   QUICK PLACE POPUP (classe personnalisée)
═══════════════════════════════════════════ */
QFrame#quickPlaceFrame {
    background-color: #1e1e2e;
    border: 1px solid #333355;
    border-radius: 10px;
}

)";
}

} // namespace Theme