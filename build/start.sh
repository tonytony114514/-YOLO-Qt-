#!/bin/bash
set -e

if [ ! -f "yolov8n.onnx" ]; then
    echo "❌ 未找到 yolov8n.onnx，请下载模型到当前目录。"
    exit 1
fi

echo "启动网络摄像头发布者..."
./camera_publisher /image_shm http://192.168.54.102:8080/video &
CAM_PID=$!
sleep 1

echo "启动推理节点..."
./yolo_inference &
YOLO_PID=$!
sleep 1

echo "启动 Qt 界面..."
./qt_display/qt_display &
QT_PID=$!

echo "演示已启动。按 Ctrl+C 停止所有进程。"
trap "kill $CAM_PID $YOLO_PID $QT_PID; exit 0" INT
wait
