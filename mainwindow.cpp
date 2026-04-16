#include "mainwindow.h"

#include <QMetaObject>
#include <QPainter>

namespace
{
const int kCellNumbers[9] = {
    7, 8, 9,
    4, 5, 6,
    1, 2, 3
};
}

MainWindow *MainWindow::instance = nullptr;

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , keyboardHook(nullptr)
    , desktopRect{0, 0, 0, 0}
    , overlayVisible(false)
    , activeRect()
    , targetPoint(0, 0)
{
    instance = this;

    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);

    updateOverlayGeometry();
    hide();

    keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, &MainWindow::keyboardProc, GetModuleHandleW(nullptr), 0);
}

MainWindow::~MainWindow()
{
    if (keyboardHook != nullptr) {
        UnhookWindowsHookEx(keyboardHook);
    }

    if (instance == this) {
        instance = nullptr;
    }
}

void MainWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    if (!overlayVisible) {
        return;
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), QColor(0, 0, 0, 96));
    painter.fillRect(activeRect, QColor(255, 255, 255, 20));

    painter.setPen(QPen(QColor(255, 255, 255, 180), 2));

    for (int index = 0; index < 9; ++index) {
        const QRect keyRect = cellRect(activeRect, index);
        painter.drawRect(keyRect.adjusted(1, 1, -1, -1));

        const int minDimension = qMin(keyRect.width(), keyRect.height());
        QFont labelFont("Segoe UI", qMax(4, minDimension / 3), QFont::Bold);
        painter.setFont(labelFont);
        painter.drawText(keyRect, Qt::AlignCenter, QString::number(kCellNumbers[index]));
    }

    painter.setPen(QPen(QColor(255, 64, 64), 3));
    painter.drawEllipse(targetPoint, 8, 8);
    painter.drawLine(targetPoint.x() - 14, targetPoint.y(), targetPoint.x() + 14, targetPoint.y());
    painter.drawLine(targetPoint.x(), targetPoint.y() - 14, targetPoint.x(), targetPoint.y() + 14);

    painter.setPen(Qt::white);
    painter.setFont(QFont("Segoe UI", 16, QFont::Medium));
    painter.drawText(rect().adjusted(0, 24, 0, 0), Qt::AlignTop | Qt::AlignHCenter,
                     QStringLiteral("1-9 refine  Num0 left click  Num. right click  Num- toggle overlay"));
}

void MainWindow::showOverlay()
{
    updateOverlayGeometry();
    ensureNumLockEnabled();
    overlayVisible = true;
    activeRect = rect();
    targetPoint = activeRect.center();
    show();
    raise();
    update();
}

void MainWindow::hideOverlay()
{
    overlayVisible = false;
    hide();
}

void MainWindow::resetSelection()
{
    if (!overlayVisible) {
        showOverlay();
        return;
    }

    activeRect = rect();
    targetPoint = activeRect.center();
    update();
}

void MainWindow::updateOverlayGeometry()
{
    desktopRect.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    desktopRect.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    desktopRect.right = desktopRect.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    desktopRect.bottom = desktopRect.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);

    setGeometry(desktopRect.left,
                desktopRect.top,
                desktopRect.right - desktopRect.left,
                desktopRect.bottom - desktopRect.top);
}

void MainWindow::handleVirtualKey(DWORD virtualKey)
{
    if (virtualKey == VK_NUMPAD0) {
        performLeftClick();
        if (overlayVisible) {
            hideOverlay();
        }
        return;
    }

    if (virtualKey == VK_DECIMAL) {
        performRightClick();
        if (overlayVisible) {
            hideOverlay();
        }
        return;
    }

    if (virtualKey == VK_SUBTRACT) {
        if (!overlayVisible) {
            showOverlay();
        } else {
            hideOverlay();
        }
        return;
    }

    if (!overlayVisible) {
        return;
    }

    const int digit = digitForVirtualKey(virtualKey);
    if (digit > 0) {
        refineSelection(digit);
    }
}

void MainWindow::refineSelection(int cellNumber)
{
    int cellIndex = -1;
    for (int index = 0; index < 9; ++index) {
        if (kCellNumbers[index] == cellNumber) {
            cellIndex = index;
            break;
        }
    }

    if (cellIndex < 0) {
        return;
    }

    activeRect = cellRect(activeRect, cellIndex);
    targetPoint = activeRect.center();
    moveCursorToTarget();
    update();
}

void MainWindow::ensureNumLockEnabled() const
{
    if ((GetKeyState(VK_NUMLOCK) & 0x0001) != 0) {
        return;
    }

    keybd_event(VK_NUMLOCK, 0x45, KEYEVENTF_EXTENDEDKEY, 0);
    keybd_event(VK_NUMLOCK, 0x45, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
}

void MainWindow::performLeftClick() const
{
    INPUT inputs[2] = {};
    inputs[0].type = INPUT_MOUSE;
    inputs[0].mi.dwFlags = MOUSEEVENTF_LEFTDOWN;
    inputs[1].type = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_LEFTUP;
    SendInput(2, inputs, sizeof(INPUT));
}

void MainWindow::performRightClick() const
{
    INPUT inputs[2] = {};
    inputs[0].type = INPUT_MOUSE;
    inputs[0].mi.dwFlags = MOUSEEVENTF_RIGHTDOWN;
    inputs[1].type = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_RIGHTUP;
    SendInput(2, inputs, sizeof(INPUT));
}

int MainWindow::digitForVirtualKey(DWORD virtualKey) const
{
    if (virtualKey >= '1' && virtualKey <= '9') {
        return static_cast<int>(virtualKey - '0');
    }

    if (virtualKey >= VK_NUMPAD1 && virtualKey <= VK_NUMPAD9) {
        return static_cast<int>(virtualKey - VK_NUMPAD0);
    }

    return -1;
}

void MainWindow::moveCursorToTarget() const
{
    SetCursorPos(targetPoint.x() + desktopRect.left, targetPoint.y() + desktopRect.top);
}

QRect MainWindow::cellRect(const QRect &bounds, int index) const
{
    const int row = index / 3;
    const int column = index % 3;
    const int cellWidth = bounds.width() / 3;
    const int cellHeight = bounds.height() / 3;

    const int left = bounds.left() + (column * cellWidth);
    const int top = bounds.top() + (row * cellHeight);
    const int right = (column == 2) ? bounds.right() : left + cellWidth - 1;
    const int bottom = (row == 2) ? bounds.bottom() : top + cellHeight - 1;

    return QRect(QPoint(left, top), QPoint(right, bottom));
}

LRESULT CALLBACK MainWindow::keyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode < 0 || instance == nullptr) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    if (wParam != WM_KEYDOWN && wParam != WM_SYSKEYDOWN) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    const KBDLLHOOKSTRUCT *hookData = reinterpret_cast<KBDLLHOOKSTRUCT *>(lParam);
    const DWORD virtualKey = hookData->vkCode;

    const bool isDigit = (virtualKey >= '1' && virtualKey <= '9')
            || (virtualKey >= VK_NUMPAD1 && virtualKey <= VK_NUMPAD9);
    const bool shouldHandle = virtualKey == VK_NUMPAD0
            || virtualKey == VK_DECIMAL
            || virtualKey == VK_SUBTRACT
            || isDigit;

    if (!shouldHandle) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    if (!instance->overlayVisible
            && virtualKey != VK_NUMPAD0
            && virtualKey != VK_DECIMAL
            && virtualKey != VK_SUBTRACT) {
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }

    QMetaObject::invokeMethod(instance, [virtualKey]() {
        if (instance != nullptr) {
            instance->handleVirtualKey(virtualKey);
        }
    }, Qt::QueuedConnection);

    return 1;
}
