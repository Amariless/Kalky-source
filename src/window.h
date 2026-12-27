#pragma once
#include "pages.h"
#include <QMainWindow>
class QListWidget;
class QStackedWidget;
class QToolButton;
class TitleBar;
class Edges;

class Window : public QMainWindow
{
    Q_OBJECT
public:
    Window();
    void setMode(int i);
    void openPanel(int which); // 0 history, 1 functions, -1 closed
    void showSettings();
protected:
    void resizeEvent(QResizeEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;
    void paintEvent(QPaintEvent *) override;
private:
    void buildMenu();
    void retranslate();
    void fillHistory();
    void fillFunctions();
    void placePanel();
    void placeFrame();
    void cutCorners();
    void fitMode();
    void welcome();
    void checkUpdates();
    Page *page() const;
    TitleBar *m_bar;
    Edges *m_edges;
    History *m_history;
    CalcPage *m_calc;
    QVector<Page *> m_tools;
    QStackedWidget *m_stack;
    QWidget *m_center, *m_side, *m_settings = nullptr, *m_notice = nullptr, *m_welcome = nullptr;
    QToolButton *m_modeButton, *m_historyButton, *m_menuButton;
    QLabel *m_sideTitle, *m_sideEmpty;
    QLineEdit *m_search;
    QListWidget *m_list;
    QToolButton *m_clear;
    int m_mode = 0, m_panel = -1;
};
