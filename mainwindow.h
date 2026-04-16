#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QPoint>
#include <QRect>
#include <QVector>
#include <QWidget>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void showOverlay();
    void hideOverlay();
    void resetSelection();
    void updateOverlayGeometry();
    void handleVirtualKey(DWORD virtualKey);
    void refineSelection(int cellNumber);
    void ensureNumLockEnabled() const;
    void performLeftClick() const;
    void performRightClick() const;
    int digitForVirtualKey(DWORD virtualKey) const;
    void moveCursorToTarget() const;
    QRect cellRect(const QRect &bounds, int index) const;
    static LRESULT CALLBACK keyboardProc(int nCode, WPARAM wParam, LPARAM lParam);

    static MainWindow *instance;

    HHOOK keyboardHook;
    RECT desktopRect;
    bool overlayVisible;
    QRect activeRect;
    QPoint targetPoint;
};

#endif // MAINWINDOW_H
