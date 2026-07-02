#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/string.hpp>
#include "SimpleShm.h"

class DetectionsToRosNode : public rclcpp::Node {
public:
    DetectionsToRosNode() : Node("detections_to_ros") {
        // 订阅共享内存中的检测结果
        sub_shm_ = std::make_unique<ShmSubscriber>("/detections_shm");

        // 发布到 ROS 话题
        pub_ros_ = this->create_publisher<std_msgs::msg::String>("/detections", 10);

        // 定时器轮询共享内存
        timer_ = this->create_wall_timer(
            std::chrono::milliseconds(100),
            std::bind(&DetectionsToRosNode::timerCallback, this));

        RCLCPP_INFO(this->get_logger(), "Detections to ROS node started.");
    }

private:
    void timerCallback() {
        std::vector<uint8_t> data;
        std::string fname;
        // 非阻塞接收
        if (sub_shm_->receive(data, &fname, 0)) {
            std::string det_str(data.begin(), data.end());
            if (!det_str.empty()) {
                auto msg = std_msgs::msg::String();
                msg.data = det_str;
                pub_ros_->publish(msg);
            }
        }
    }

    std::unique_ptr<ShmSubscriber> sub_shm_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr pub_ros_;
    rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char **argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<DetectionsToRosNode>());
    rclcpp::shutdown();
    return 0;
}
