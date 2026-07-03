#include <memory>
#include <string>
#include <algorithm>
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/joy.hpp"
#include "mavros_msgs/msg/manual_control.hpp"
#include "mavros_msgs/srv/command_bool.hpp"
#include "mavros_msgs/srv/set_mode.hpp"

class JoystickNode : public rclcpp::Node
{
public:
    JoystickNode() : Node("joystick_node")
    {
        subscription_ = this->create_subscription<sensor_msgs::msg::Joy>(
            "joy", 10,
            std::bind(&JoystickNode::joy_callback, this, std::placeholders::_1));

        publisher_ = this->create_publisher<mavros_msgs::msg::ManualControl>(
            "/mavros/manual_control/send", 10);

        arming_client_ = this->create_client<mavros_msgs::srv::CommandBool>(
            "/mavros/cmd/arming");

        set_mode_client_ = this->create_client<mavros_msgs::srv::SetMode>(
            "/mavros/set_mode");

        RCLCPP_INFO(this->get_logger(), "Joystick node started, mapping ready.");
    }

private:
    // Raw axis indices (Xbox 360 controller, as confirmed from /joy)
    static constexpr int AXIS_LEFT_X  = 0;  // lateral
    static constexpr int AXIS_LEFT_Y  = 1;  // forward/back
    static constexpr int AXIS_L2      = 2;  // throttle down
    static constexpr int AXIS_RIGHT_X = 3;  // yaw
    // axes[4] (right stick Y) reserved for pitch later
    static constexpr int AXIS_R2      = 5;  // throttle up

    static constexpr int BUTTON_A  = 0;  // arm
    static constexpr int BUTTON_B  = 1;  // disarm
    static constexpr int BUTTON_X  = 2;  // mode: MANUAL
    static constexpr int BUTTON_Y  = 3;  // mode: STABILIZE
    static constexpr int BUTTON_L1 = 4;  // mode: DEPTH_HOLD
    static constexpr int BUTTON_R1 = 5;  // mode: GUIDED

    void joy_callback(const sensor_msgs::msg::Joy::SharedPtr msg)
    {
        if (msg->axes.size() < 6) {
            RCLCPP_WARN(this->get_logger(), "Joy message has fewer axes than expected.");
            return;
        }
        if (msg->buttons.size() < 6) {
            RCLCPP_WARN(this->get_logger(), "Joy message has fewer buttons than expected.");
            return;
        }

        publish_manual_control(msg);
        handle_arm_disarm_buttons(msg);
        handle_mode_buttons(msg);
    }

    void publish_manual_control(const sensor_msgs::msg::Joy::SharedPtr & msg)
    {
        auto out = mavros_msgs::msg::ManualControl();

        out.x = -msg->axes[AXIS_LEFT_Y] * 1000.0f;
        out.y = msg->axes[AXIS_LEFT_X] * 1000.0f;

        float l2_pressed = (1.0f - msg->axes[AXIS_L2]) / 2.0f;
        float r2_pressed = (1.0f - msg->axes[AXIS_R2]) / 2.0f;
        out.z = (r2_pressed - l2_pressed) * 1000.0f;

        out.r = msg->axes[AXIS_RIGHT_X] * 1000.0f;
        out.buttons = 0;

        publisher_->publish(out);
    }

    void handle_arm_disarm_buttons(const sensor_msgs::msg::Joy::SharedPtr & msg)
    {
        bool a_pressed = msg->buttons[BUTTON_A] == 1;
        bool b_pressed = msg->buttons[BUTTON_B] == 1;

        if (a_pressed && !prev_a_pressed_) {
            call_arming_service(true);
        }
        if (b_pressed && !prev_b_pressed_) {
            call_arming_service(false);
        }

        prev_a_pressed_ = a_pressed;
        prev_b_pressed_ = b_pressed;
    }

    void handle_mode_buttons(const sensor_msgs::msg::Joy::SharedPtr & msg)
    {
        bool x_pressed  = msg->buttons[BUTTON_X]  == 1;
        bool y_pressed  = msg->buttons[BUTTON_Y]  == 1;
        bool l1_pressed = msg->buttons[BUTTON_L1] == 1;
        bool r1_pressed = msg->buttons[BUTTON_R1] == 1;

        if (x_pressed && !prev_x_pressed_) {
            call_set_mode_service("MANUAL");
        }
        if (y_pressed && !prev_y_pressed_) {
            call_set_mode_service("STABILIZE");
        }
        if (l1_pressed && !prev_l1_pressed_) {
            call_set_mode_service("DEPTH_HOLD");
        }
        if (r1_pressed && !prev_r1_pressed_) {
            call_set_mode_service("GUIDED");
        }

        prev_x_pressed_  = x_pressed;
        prev_y_pressed_  = y_pressed;
        prev_l1_pressed_ = l1_pressed;
        prev_r1_pressed_ = r1_pressed;
    }

    void call_arming_service(bool arm)
    {
        if (!arming_client_->service_is_ready()) {
            RCLCPP_WARN(this->get_logger(), "Arming service not available yet.");
            return;
        }

        auto request = std::make_shared<mavros_msgs::srv::CommandBool::Request>();
        request->value = arm;

        RCLCPP_INFO(this->get_logger(), "Requesting %s...", arm ? "ARM" : "DISARM");

        arming_client_->async_send_request(
            request,
            [this, arm](rclcpp::Client<mavros_msgs::srv::CommandBool>::SharedFuture future)
            {
                auto result = future.get();
                if (result->success) {
                    RCLCPP_INFO(this->get_logger(), "%s succeeded.", arm ? "ARM" : "DISARM");
                } else {
                    RCLCPP_WARN(this->get_logger(), "%s failed (result code: %d).",
                                arm ? "ARM" : "DISARM", result->result);
                }
            });
    }

    void call_set_mode_service(const std::string & mode)
    {
        if (!set_mode_client_->service_is_ready()) {
            RCLCPP_WARN(this->get_logger(), "set_mode service not available yet.");
            return;
        }

        auto request = std::make_shared<mavros_msgs::srv::SetMode::Request>();
        request->custom_mode = mode;

        RCLCPP_INFO(this->get_logger(), "Requesting mode: %s...", mode.c_str());

        set_mode_client_->async_send_request(
            request,
            [this, mode](rclcpp::Client<mavros_msgs::srv::SetMode>::SharedFuture future)
            {
                auto result = future.get();
                if (result->mode_sent) {
                    RCLCPP_INFO(this->get_logger(), "Mode change to %s sent successfully.", mode.c_str());
                } else {
                    RCLCPP_WARN(this->get_logger(), "Mode change to %s failed to send.", mode.c_str());
                }
            });
    }

    rclcpp::Subscription<sensor_msgs::msg::Joy>::SharedPtr subscription_;
    rclcpp::Publisher<mavros_msgs::msg::ManualControl>::SharedPtr publisher_;
    rclcpp::Client<mavros_msgs::srv::CommandBool>::SharedPtr arming_client_;
    rclcpp::Client<mavros_msgs::srv::SetMode>::SharedPtr set_mode_client_;

    bool prev_a_pressed_ = false;
    bool prev_b_pressed_ = false;
    bool prev_x_pressed_ = false;
    bool prev_y_pressed_ = false;
    bool prev_l1_pressed_ = false;
    bool prev_r1_pressed_ = false;
};

int main(int argc, char * argv[])
{
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<JoystickNode>());
    rclcpp::shutdown();
    return 0;
}