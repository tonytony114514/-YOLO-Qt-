#include "mainwindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QPainter>
#include <QDateTime>
#include <sstream>
#include <vector>
#include <chrono>
#include <opencv2/opencv.hpp>
#include <nlohmann/json.hpp>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("YOLO 实时检测 (可调参)");

    // 等待图像共享内存
    m_imageSub = nullptr;
    while (!m_imageSub) {
        try { m_imageSub = new ShmSubscriber("/image_shm"); }
        catch (...) {
            std::cerr << "Waiting for /image_shm...\n";
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }

    // 等待检测结果共享内存
    m_detSub = nullptr;
    while (!m_detSub) {
        try { m_detSub = new ShmSubscriber("/detections_shm"); }
        catch (...) {
            std::cerr << "Waiting for /detections_shm...\n";
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }

    // 创建控制参数发布器（自动创建 /control_shm）
    m_ctrlPub = new ShmPublisher("/control_shm", 4096, true);

    // ---- UI 布局 ----
    m_imageLabel = new QLabel(this);
    m_imageLabel->setMinimumSize(640, 480);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_imageLabel->setStyleSheet("border: 1px solid black");

    m_statsLabel = new QLabel("帧率: 0.0 FPS", this);

    QPushButton *screenshotBtn = new QPushButton("截图", this);
    QPushButton *quitBtn = new QPushButton("退出", this);
    connect(screenshotBtn, &QPushButton::clicked, this, &MainWindow::onScreenshot);
    connect(quitBtn, &QPushButton::clicked, this, &MainWindow::onQuit);

    // 控制面板
    QLabel *confLabel = new QLabel("置信度阈值", this);
    m_confSlider = new QSlider(Qt::Horizontal, this);
    m_confSlider->setRange(0, 100);
    m_confSlider->setValue(50);
    m_confSlider->setTickPosition(QSlider::TicksBelow);
    m_confSlider->setTickInterval(10);

    QLabel *nmsLabel = new QLabel("NMS IoU 阈值", this);
    m_nmsSlider = new QSlider(Qt::Horizontal, this);
    m_nmsSlider->setRange(0, 100);
    m_nmsSlider->setValue(50);
    m_nmsSlider->setTickPosition(QSlider::TicksBelow);
    m_nmsSlider->setTickInterval(10);

    m_nmsCheckBox = new QCheckBox("启用 NMS", this);
    m_nmsCheckBox->setChecked(true);

    connect(m_confSlider, &QSlider::valueChanged, this, &MainWindow::publishParams);
    connect(m_nmsSlider, &QSlider::valueChanged, this, &MainWindow::publishParams);
    connect(m_nmsCheckBox, &QCheckBox::toggled, this, &MainWindow::publishParams);

    QVBoxLayout *layout = new QVBoxLayout;
    layout->addWidget(m_imageLabel);
    layout->addWidget(m_statsLabel);

    QHBoxLayout *btnLayout = new QHBoxLayout;
    btnLayout->addWidget(screenshotBtn);
    btnLayout->addWidget(quitBtn);
    layout->addLayout(btnLayout);

    layout->addWidget(confLabel);
    layout->addWidget(m_confSlider);
    layout->addWidget(nmsLabel);
    layout->addWidget(m_nmsSlider);
    layout->addWidget(m_nmsCheckBox);

    QWidget *central = new QWidget(this);
    central->setLayout(layout);
    setCentralWidget(central);

    // 显示定时器
    m_displayTimer = new QTimer(this);
    connect(m_displayTimer, &QTimer::timeout, this, &MainWindow::updateDisplay);
    m_displayTimer->start(33);

    // 控制参数定时发布（防止漏发）
    m_ctrlTimer = new QTimer(this);
    connect(m_ctrlTimer, &QTimer::timeout, this, &MainWindow::publishParams);
    m_ctrlTimer->start(100);

    m_lastTime = std::chrono::steady_clock::now();
    publishParams();
}

MainWindow::~MainWindow() {
    m_displayTimer->stop();
    m_ctrlTimer->stop();
    delete m_imageSub;
    delete m_detSub;
    delete m_ctrlPub;
}

void MainWindow::publishParams() {
    nlohmann::json j;
    j["conf_threshold"] = m_confSlider->value() / 100.0f;
    j["nms_threshold"]  = m_nmsSlider->value() / 100.0f;
    j["enable_nms"]     = m_nmsCheckBox->isChecked();
    std::string json_str = j.dump();
    m_ctrlPub->publish(json_str.data(), json_str.size(), "control", 0);
}

void MainWindow::updateDisplay() {
    // 读取最新图像
    std::vector<uint8_t> imgData;
    std::string imgFname;
    if (m_imageSub->receive(imgData, &imgFname, 0)) {
        m_lastImage = imgData;
        m_frameCount++;
    }

    // 读取最新检测结果
    std::vector<uint8_t> detData;
    std::string detFname;
    if (m_detSub->receive(detData, &detFname, 0)) {
        m_lastDetections.assign(detData.begin(), detData.end());
    }

    // 计算 FPS
    auto now = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double>(now - m_lastTime).count();
    if (elapsed >= 1.0) {
        m_fps = m_frameCount / elapsed;
        m_frameCount = 0;
        m_lastTime = now;
        m_statsLabel->setText(QString("帧率: %1 FPS").arg(m_fps, 0, 'f', 1));
    }

    if (m_lastImage.empty()) return;

    // 显示图像并绘制检测框
    QImage qimg = QImage::fromData(m_lastImage.data(), m_lastImage.size(), "JPEG");
    if (qimg.isNull()) return;

    if (!m_lastDetections.empty()) {
        QPainter painter(&qimg);
        painter.setPen(QPen(Qt::red, 2));
        painter.setFont(QFont("Arial", 10));
        std::istringstream iss(m_lastDetections);
        std::string det;
        while (std::getline(iss, det, ';')) {
            if (det.empty()) continue;
            std::replace(det.begin(), det.end(), ',', ' ');
            std::istringstream detStream(det);
            int cls, x1, y1, x2, y2;
            float conf;
            detStream >> cls >> x1 >> y1 >> x2 >> y2 >> conf;
            painter.drawRect(x1, y1, x2 - x1, y2 - y1);
            painter.drawText(x1, y1 - 5, QString("cls:%1 conf:%2").arg(cls).arg(conf, 0, 'f', 2));
        }
        painter.end();
    }

    m_imageLabel->setPixmap(QPixmap::fromImage(qimg).scaled(
        m_imageLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void MainWindow::onScreenshot() {
    if (m_lastImage.empty()) return;
    QString filename = "screenshot_" +
        QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".jpg";
    QImage img = QImage::fromData(m_lastImage.data(), m_lastImage.size(), "JPEG");
    img.save(filename);
    std::cout << "截图保存: " << filename.toStdString() << std::endl;
}

void MainWindow::onQuit() {
    close();
}
