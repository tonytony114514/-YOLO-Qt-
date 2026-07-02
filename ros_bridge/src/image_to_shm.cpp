#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <cv_bridge/cv_bridge.h>
#include "SimpleShm.h"

class ImageToShmNode : public rclcpp::Node {
public:
    ImageToShmNode() : Node("image_to_shm") {
        // 创建共享内存发布者（如果不存在则创建）
        pub_ = std::make_unique<ShmPublisher>("/image_shm", 50 * 1024 * 1024, true);

        // 订阅 ROS 图像话题
        sub_ = this->create_subscription<sensor_msgs::msg::Image>(
            "/camera/image_raw", 10,
            std::bind(&ImageToShmNode::imageCallback, this, std::placeholders::_1));

        RCLCPP_INFO(this->get_logger(), "Image to Shared Memory node started.");
    }

private:
    void imageCallback(const sensor_msgs::msg::Image::SharedPtr msg) {
        try {
            // 转换为 OpenCV 图像
            cv::Mat img = cv_bridge::toCvCopy(msg, "bgr8")->image;
            // 压缩为 JPEG
            std::vector<uchar> buf;
            cv::imencode(".jpg", img, buf, {cv::IMWRITE_JPEG_QUALITY, 80});
            // 写入共享内存
            pub_->publish(buf.data(), buf.size(), "camera_frame", -1);
        } catch (const std::exception &e) {
            RCLCPP_ERROR(this->get_logger(), "Error: %s", e.what());
        }
    }

    std::unique_ptr<ShmPublisher> pub_;
    rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr sub_;
};

int main(int argc, char **argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<ImageToShmNode>());
    rclcpp::shutdown();
    return 0;
}
