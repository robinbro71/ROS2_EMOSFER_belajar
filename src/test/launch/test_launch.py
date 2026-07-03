from launch import LaunchDescription
from launch.actions import ExecuteProcess
from launch_ros.actions import Node

def generate_launch_description():
    return LaunchDescription([
        ExecuteProcess(
            cmd=[
                'mavproxy.py',
                '--master=/dev/ttyUSB0',
                '--baudrate', '57600',
                '--out', 'udp:127.0.0.1:14540',
                '--out', 'udp:127.0.0.1:14550', 
                '--out', 'udp:192.168.1.100:14560' 
            ],
            name='mavproxy',
            prefix='xterm -hold -title "MAVProxy" -e',
            output='screen'
        ),
        Node(
            package='test',
            executable='talker',
            name='minimal_publisher',
            prefix='xterm -e',
            output='screen'
        ),
        Node(
            package='test',
            executable='listener',
            name='minimal_subscriber',
            prefix='xterm -e',
            output='screen'
        ),
        Node(
            package='mavros',
            executable='mavros_node',
            prefix='xterm -hold -title "MAVROS Bridge" -e',
            output='screen',
            parameters=[
                {'fcu_url': 'udp://127.0.0.1:14540@'}
            ]
        ),
        Node(
            package='joy',
            executable='joy_node',
            name='joy_node',
            prefix='xterm -hold -title "Joy Node" -e',
            output='screen'
        ),
        Node(
            package='joystick',
            executable='joystick_node',
            name='joystick_node',
            prefix='xterm -hold -title "Joystick Mapper" -e',
            output='screen'
        ),
    ])