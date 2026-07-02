#include "SimpleShm.h"
#include <opencv2/opencv.hpp>
#include <iostream>
#include <thread>
#include <chrono>
#include <signal.h>

static volatile sig_atomic_t running = 1;
void sigint_handler(int) { running = 0; }

int main(int argc, char* argv[]) {
    signal(SIGINT, sigint_handler);

    std::string shm_name = "/image_shm";
    std::string camera_url = "http://192.168.54.102:8080/video";  // 默认网络摄像头地址

    if (argc >= 2) shm_name = argv[1];
    if (argc >= 3) camera_url = argv[2];

    cv::VideoCapture cap(camera_url);
    if (!cap.isOpened()) {
        std::cerr << "无法打开网络摄像头: " << camera_url << std::endl;
        return 1;
    }
    std::cerr << "[CAM] 已连接摄像头: " << camera_url << std::endl;

    ShmPublisher pub(shm_name, 50 * 1024 * 1024, true);
    std::cerr << "[CAM] 共享内存 " << shm_name << " 已创建" << std::endl;

    cv::Mat frame;
    std::vector<uchar> jpeg_buf;
    uint64_t fid = 0;

    while (running) {
        cap >> frame;
        if (frame.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        cv::imencode(".jpg", frame, jpeg_buf, {cv::IMWRITE_JPEG_QUALITY, 80});
        std::string fname = "cam_" + std::to_string(fid++) + ".jpg";
        pub.publish(jpeg_buf.data(), jpeg_buf.size(), fname.c_str(), -1);
    }

    cap.release();
    return 0;
}
