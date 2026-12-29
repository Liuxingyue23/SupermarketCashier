#pragma once
#include <QApplication>
inline void applyTheme(QApplication &app)
{
    app.setStyle("Fusion");
    app.setStyleSheet(R"(
        QWidget { font-family: "Microsoft YaHei UI"; font-size:14px; color:#183b39; }
        QMainWindow,QDialog { background:#f1f5f5; }
        QMenuBar,QMenu,QStatusBar { background:white; }
        QMenu::item:selected,QMenuBar::item:selected { background:#d6f3ea; }
        QPushButton,QToolButton,QComboBox,QDateEdit,QLineEdit,QSpinBox,QDoubleSpinBox {
            background:white;border:1px solid #d2dedd;border-radius:7px;padding:7px 10px;
        }
        QPushButton:hover,QToolButton:hover { background:#def4ec; border-color:#22866f; }
        QPushButton:disabled,QToolButton:disabled { color:#829994; }
        QLineEdit:focus { border:1px solid #087961; }
        QTableView,QListWidget,QPlainTextEdit {background:white;border:1px solid #dce5e2;border-radius:8px;
            gridline-color:#edf3f1;selection-background-color:#c9f0e3;selection-color:#114438;alternate-background-color:#f6faf9;}
        QHeaderView::section {background:#e0ece9;padding:8px 3px;border:none;color:#355952;}
        QFrame#rail { background:#113d38; border-radius:14px; }
        #rail QPushButton { background:transparent; color:#e0f4ed;border:none;padding:12px;text-align:left; }
        #rail QPushButton:hover { background:#266054; }
        #rail QPushButton:disabled { color:#7a9993; }
        #rail QPushButton#current { background:#c5eed3;color:#0d493d;font-weight:bold; }
        QPushButton#payButton,QPushButton#loginBtn,QPushButton#SearchandAdd {
            background:#08765e;color:white;font-weight:bold;border:none;padding:10px 14px;
        }
        QPushButton#payButton:hover,QPushButton#loginBtn:hover,QPushButton#SearchandAdd:hover { background:#105748; }
        QLabel#label_totalMoney {font:bold 24px "Segoe UI";color:#076b55;}
        QFrame#card {background:white;border:1px solid #dce5e2;border-radius:11px;}
        #card QToolButton {border:none;font-size:13px;padding:3px;}
        QScrollArea {border:none;background:transparent;}
        QProgressBar {background:#e0ebe9;border:none;border-radius:4px;}
        QProgressBar::chunk {background:#99d8bd;border-radius:4px;}
    )");
}
