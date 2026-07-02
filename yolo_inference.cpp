#include <opencv2/opencv.hpp>
#include <onnxruntime_cxx_api.h>
#include "SimpleShm.h"
#include <iostream>
#include <vector>
#include <sstream>
#include <unistd.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// 预处理
cv::Mat preprocess(const cv::Mat& img, int input_w, int input_h) {
    cv::Mat resized, blob;
    cv::resize(img, resized, cv::Size(input_w, input_h));
    resized.convertTo(blob, CV_32F, 1.0 / 255.0);
    return blob;
}

// IoU
float iou(const std::vector<float>& boxA, const std::vector<float>& boxB) {
    float xA = std::max(boxA[0], boxB[0]);
    float yA = std::max(boxA[1], boxB[1]);
    float xB = std::min(boxA[2], boxB[2]);
    float yB = std::min(boxA[3], boxB[3]);
    float interArea = std::max(0.0f, xB - xA) * std::max(0.0f, yB - yA);
    float areaA = (boxA[2] - boxA[0]) * (boxA[3] - boxA[1]);
    float areaB = (boxB[2] - boxB[0]) * (boxB[3] - boxB[1]);
    return interArea / (areaA + areaB - interArea);
}

struct DetectionParams {
    float conf_threshold = 0.8f;
    float nms_threshold = 0.8f;
    bool enable_nms = true;
};

std::string postprocess(float* scores, float* boxes,
                        int num_boxes, int num_classes,
                        int img_w, int img_h,
                        const DetectionParams& params) {
    struct Detection {
        int cls;
        float conf;
        std::vector<float> box;
    };
    std::vector<Detection> detections;

    for (int i = 0; i < num_boxes; ++i) {
        float max_conf = 0;
        int best_class = -1;
        for (int j = 0; j < num_classes; ++j) {
            float conf = scores[i * num_classes + j];
            if (conf > max_conf) {
                max_conf = conf;
                best_class = j;
            }
        }
        if (max_conf < params.conf_threshold) continue;

        float x1 = boxes[i * 4 + 0] * img_w;
        float y1 = boxes[i * 4 + 1] * img_h;
        float x2 = boxes[i * 4 + 2] * img_w;
        float y2 = boxes[i * 4 + 3] * img_h;

        detections.push_back({best_class, max_conf, {x1, y1, x2, y2}});
    }

    std::sort(detections.begin(), detections.end(),
              [](const Detection& a, const Detection& b) { return a.conf > b.conf; });

    std::vector<bool> suppressed(detections.size(), false);
    if (params.enable_nms) {
        for (size_t i = 0; i < detections.size(); ++i) {
            if (suppressed[i]) continue;
            for (size_t j = i + 1; j < detections.size(); ++j) {
                if (suppressed[j]) continue;
                if (detections[i].cls == detections[j].cls &&
                    iou(detections[i].box, detections[j].box) > params.nms_threshold) {
                    suppressed[j] = true;
                }
            }
        }
    }

    std::ostringstream oss;
    for (size_t i = 0; i < detections.size(); ++i) {
        if (suppressed[i]) continue;
        const auto& d = detections[i];
        oss << d.cls << "," << (int)d.box[0] << "," << (int)d.box[1] << ","
            << (int)d.box[2] << "," << (int)d.box[3] << "," << d.conf << ";";
    }
    return oss.str();
}

DetectionParams readParams(ShmSubscriber* ctrlSub, DetectionParams last) {
    std::vector<uint8_t> ctrlData;
    std::string ctrlFname;
    if (ctrlSub->receive(ctrlData, &ctrlFname, 0)) {
        try {
            std::string json_str(ctrlData.begin(), ctrlData.end());
            json j = json::parse(json_str);
            if (j.contains("conf_threshold")) last.conf_threshold = j["conf_threshold"];
            if (j.contains("nms_threshold"))  last.nms_threshold  = j["nms_threshold"];
            if (j.contains("enable_nms"))     last.enable_nms     = j["enable_nms"];
        } catch (...) {}
    }
    return last;
}

int main() {
    // 等待图像共享内存
    ShmSubscriber *imgSub = nullptr;
    while (!imgSub) {
        try { imgSub = new ShmSubscriber("/image_shm"); }
        catch (...) { std::cerr << "Waiting for /image_shm...\n"; sleep(1); }
    }

    // 发布检测结果
    ShmPublisher detPub("/detections_shm", 10 * 1024 * 1024, true);

    // 等待控制参数共享内存
    ShmSubscriber *ctrlSub = nullptr;
    while (!ctrlSub) {
        try { ctrlSub = new ShmSubscriber("/control_shm"); }
        catch (...) { std::cerr << "Waiting for /control_shm...\n"; sleep(1); }
    }

    DetectionParams params;
    params.conf_threshold = 0.8f;
    params.nms_threshold = 0.8f;
    params.enable_nms = true;

    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "YOLO");
    Ort::SessionOptions opts;
    opts.SetIntraOpNumThreads(1);
    Ort::Session session(env, "yolov8n.onnx", opts);

    std::vector<const char*> input_names = {"input"};
    std::vector<const char*> output_names = {"scores", "boxes"};

    std::vector<uint8_t> imgData;
    std::string fname;
    while (imgSub->receive(imgData, &fname, 1000)) {
        params = readParams(ctrlSub, params);

        cv::Mat img = cv::imdecode(imgData, cv::IMREAD_COLOR);
        if (img.empty()) continue;

        const int model_w = 320;
        const int model_h = 240;
        cv::Mat blob = preprocess(img, model_w, model_h);
        std::vector<float> input_data(blob.ptr<float>(), blob.ptr<float>() + blob.total() * blob.channels());
        std::vector<int64_t> input_shape = {1, 3, model_h, model_w};

        Ort::MemoryInfo memInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        Ort::Value input_tensor = Ort::Value::CreateTensor<float>(memInfo, input_data.data(),
            input_data.size(), input_shape.data(), input_shape.size());

        auto outputs = session.Run(Ort::RunOptions{nullptr},
            input_names.data(), &input_tensor, 1,
            output_names.data(), output_names.size());

        float* scores_data = outputs[0].GetTensorMutableData<float>();
        float* boxes_data  = outputs[1].GetTensorMutableData<float>();
        auto scores_shape = outputs[0].GetTensorTypeAndShapeInfo().GetShape();
        auto boxes_shape  = outputs[1].GetTensorTypeAndShapeInfo().GetShape();
        int num_boxes = scores_shape[1];
        int num_classes = scores_shape[2];

        std::string det_str = postprocess(scores_data, boxes_data,
                                          num_boxes, num_classes,
                                          img.cols, img.rows, params);
        detPub.publish(det_str.data(), det_str.size(), "yolo_dets", -1);
    }
    delete imgSub;
    delete ctrlSub;
    return 0;
}
