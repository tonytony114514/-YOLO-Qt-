#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QCheckBox>
#include "SimpleShm.h"

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void updateDisplay();
    void onScreenshot();
    void onQuit();
    void publishParams();

private:
    // 共享内存
    ShmSubscriber *m_imageSub;
    ShmSubscriber *m_detSub;
    ShmPublisher  *m_ctrlPub;      // 发布控制参数到 /control_shm

    // UI
    QLabel *m_imageLabel;
    QLabel *m_statsLabel;
    QSlider *m_confSlider;
    QSlider *m_nmsSlider;
    QCheckBox *m_nmsCheckBox;
    QTimer *m_displayTimer;
    QTimer *m_ctrlTimer;

    std::vector<uint8_t> m_lastImage;
    std::string m_lastDetections;
    int m_frameCount = 0;
    double m_fps = 0.0;
    std::chrono::steady_clock::time_point m_lastTime;
};

#endif // MAINWINDOW_H
