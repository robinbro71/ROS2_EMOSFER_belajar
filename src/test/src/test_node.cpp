#include <chrono>
#include <memory>
#include "rclcpp/rclcpp.hpp"
#include <iostream>
#include "mavros_msgs/msg/state.hpp"
#include "mavros_msgs/srv/command_long.hpp"
#include "mavros_msgs/srv/command_bool.hpp"

using namespace std::chrono_literals;
// using namespace std;

class TestNode : public rclcpp::Node
{
public:
    TestNode() : Node("test_node")
    {
        fcu_connected_ = false;
        test_triggered_ = false; 

        // 2. Initialize the Arming Client
        arming_client_ = this->create_client<mavros_msgs::srv::CommandBool>("/uas1/cmd/arming");
        command_client_ = this->create_client<mavros_msgs::srv::CommandLong>("/uas1/cmd/command");
        state_sub_ = this->create_subscription<mavros_msgs::msg::State>(
            "/mavros/state", 
            rclcpp::QoS(10),
            std::bind(&TestNode::state_callback, this, std::placeholders::_1)
        );

        timer_ = this->create_wall_timer(
            5ms, 
            std::bind(&TestNode::timer_callback, this)
        );
        RCLCPP_INFO(this->get_logger(), "Node initialized. System locked until Pixhawk connects...");
    }
    void send_motor_test(int motor_num, int pwm_value, float duration_seconds)
    {
        // Check if MAVROS is alive
        if (!command_client_->wait_for_service(std::chrono::seconds(1))) {
            RCLCPP_ERROR(this->get_logger(), "MAVROS command service not available!");
            return;
        }

        auto request = std::make_shared<mavros_msgs::srv::CommandLong::Request>();
        request->command = 209;                 // MAV_CMD_DO_MOTOR_TEST ID
        request->param1 = motor_num;            // Motor number (1, 2, 3, etc.)
        request->param2 = 2;                    // Throttle type (2 means specifying exact PWM)
        request->param3 = pwm_value;            // PWM target (e.g., 1600 for forward, 1400 reverse)
        request->param4 = duration_seconds;    // Spin duration in seconds

        RCLCPP_INFO(this->get_logger(), "Sending test command: Motor %d at %d PWM for %.1fs", 
                    motor_num, pwm_value, duration_seconds);

        // Send asynchronously so your 200Hz loop doesn't freeze
        command_client_->async_send_request(request, 
            [this](rclcpp::Client<mavros_msgs::srv::CommandLong>::SharedFuture future) {
                auto response = future.get();
                if (response->success) {
                    RCLCPP_INFO(this->get_logger(), "Motor test command accepted by Pixhawk!");
                } else {
                    RCLCPP_ERROR(this->get_logger(), "Pixhawk REJECTED the motor test command!");
                }
            });
    }
    void set_arm_state(bool arm_target)
    {
        if (!arming_client_->wait_for_service(std::chrono::seconds(1))) {
            RCLCPP_ERROR(this->get_logger(), "Arming service not available!");
            return;
        }

        auto request = std::make_shared<mavros_msgs::srv::CommandBool::Request>();
        request->value = arm_target; // true = arm, false = disarm

        RCLCPP_INFO(this->get_logger(), "Sending command: Requesting %s...", arm_target ? "ARM" : "DISARM");

        arming_client_->async_send_request(request, 
            [this, arm_target](rclcpp::Client<mavros_msgs::srv::CommandBool>::SharedFuture future) {
                auto response = future.get();
                if (response->success) {
                    RCLCPP_INFO(this->get_logger(), "System successfully %sED!", arm_target ? "ARM" : "DISARM");
                } else {
                    RCLCPP_ERROR(this->get_logger(), "Pixhawk REJECTED the %s command!", arm_target ? "ARM" : "DISARM");
                }
            });
    }

private:
    bool fcu_connected_;
    bool test_triggered_;
    rclcpp::Subscription<mavros_msgs::msg::State>::SharedPtr state_sub_;
    rclcpp::Client<mavros_msgs::srv::CommandLong>::SharedPtr command_client_;
    rclcpp::Client<mavros_msgs::srv::CommandBool>::SharedPtr arming_client_;
    rclcpp::TimerBase::SharedPtr timer_;
    void state_callback(const mavros_msgs::msg::State::SharedPtr msg)
    {
        fcu_connected_ = msg->connected;
    }
    void timer_callback()
    {
        // RCLCPP_INFO(this->get_logger(), "Hello World");
        if (!fcu_connected_) {
            RCLCPP_WARN_THROTTLE(this->get_logger(), *this->get_clock(), 1000, "Pixhawk disconnected! Node locked.");
            return;
        }
        if (!test_triggered_) {
            test_triggered_ = true;

            // Example: Spin Motor 1 at 1600 PWM for 2.5 seconds
            set_arm_state(true);
            send_motor_test(1, 1600, 2.5); 
        }
        RCLCPP_INFO(this->get_logger(), "Hello World [SYSTEM ACTIVE]");
    }
};

int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<TestNode>());
    rclcpp::shutdown();
    return 0;
}