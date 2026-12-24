#pragma once
static const char* THEME = R"(
QWidget { background:#f5f3ff; color:#1e1b4b; font-size:14px; }
QLabel#header { background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #6d28d9,stop:1 #db2777);
  color:white; font-size:22px; font-weight:bold; padding:16px; border-radius:12px; }
QLabel#green, QLabel#red, QLabel#orange { color:white; font-weight:bold; padding:10px; border-radius:10px; }
QLabel#green { background:#059669; } QLabel#red { background:#e11d48; } QLabel#orange { background:#d97706; }
QPushButton { background:#7c3aed; color:white; padding:9px 18px; border:0; border-radius:8px; font-weight:bold; }
QPushButton:hover { background:#db2777; } QPushButton:disabled { background:#a8a29e; }
QTabBar::tab { background:#ede9fe; padding:10px 22px; border-radius:8px; margin:2px; }
QTabBar::tab:selected { background:#4f46e5; color:white; }
QTableWidget { background:white; alternate-background-color:#f5f3ff; border:1px solid #c4b5fd; }
QHeaderView::section { background:#4f46e5; color:white; padding:6px; border:0; font-weight:bold; }
QComboBox { background:white; padding:7px; border:2px solid #a78bfa; border-radius:8px; }
QPlainTextEdit { background:#1e1b4b; color:#a7f3d0; font-family:monospace; border-radius:8px; }
QLineEdit { background:white; border:0; }
QProgressBar { background:#ede9fe; border:0; border-radius:6px; text-align:center; }
QProgressBar::chunk { background:#db2777; border-radius:6px; }
QCheckBox { font-weight:bold; color:#6d28d9; }
)";
