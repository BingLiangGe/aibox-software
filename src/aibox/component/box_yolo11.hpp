#ifndef __BOX_YOLO11_H__
#define __BOX_YOLO11_H__

#include <cstdio>
#include <cstring>
#include <numeric>
#include <pthread.h>

#include <opencv2/opencv.hpp>
#include "base/common.hpp"
#include "base/detection.hpp"
#include "middleware/io.hpp"
#include "utilities/file.hpp"

#include <ax_sys_api.h>
#include <ax_engine_api.h>

#define YOLO11_IMG_H 640
#define YOLO11_IMG_W 640

const char *CLASS_NAMES[] = {
	"person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck", "boat", "traffic light",
	"fire hydrant", "stop sign", "parking meter", "bench", "bird", "cat", "dog", "horse", "sheep", "cow",
	"elephant", "bear", "zebra", "giraffe", "backpack", "umbrella", "handbag", "tie", "suitcase", "frisbee",
	"skis", "snowboard", "sports ball", "kite", "baseball bat", "baseball glove", "skateboard", "surfboard",
	"tennis racket", "bottle", "wine glass", "cup", "fork", "knife", "spoon", "bowl", "banana", "apple",
	"sandwich", "orange", "broccoli", "carrot", "hot dog", "pizza", "donut", "cake", "chair", "couch",
	"potted plant", "bed", "dining table", "toilet", "tv", "laptop", "mouse", "remote", "keyboard", "cell phone",
	"microwave", "oven", "toaster", "sink", "refrigerator", "book", "clock", "vase", "scissors", "teddy bear",
	"hair drier", "toothbrush"
};
int NUM_CLASS = 80;

const float PROB_THRESHOLD = 0.45f;
const float NMS_THRESHOLD  = 0.45f;

class CBoxYolo11 {
public:
	CBoxYolo11(void) = default;
	virtual ~CBoxYolo11(void) = default;

	int load_model(const std::string &model)
	{
		int ret = 0;

		auto model_file_flag = utilities::file_exist(model);
		if (!model_file_flag) {
			fprintf(stderr, "Model file (%s) is not exist, please check it.\n", model.c_str());
			return -1;
		}

		// 1. 加载模型
		std::vector<char> model_buffer;
		if (!utilities::read_file(model, model_buffer)) {
			fprintf(stderr, "Read Run-Joint model(%s) file failed.\n", model.c_str());
			return false;
		}

		// 2. 创建推理引擎句柄并加载模型
		ret = AX_ENGINE_CreateHandle(&m_handle, model_buffer.data(), model_buffer.size());
		if (ret) {
			fprintf(stdout, "AX_ENGINE_CreateHandle fail, ret = 0x%x\n", ret);
			return false;
		}

		// 3. 创建推理需要的上下文
		ret = AX_ENGINE_CreateContext(m_handle);
		if (ret) {
			fprintf(stdout, "AX_ENGINE_CreateContext fail, ret = 0x%x\n", ret);
			goto end;
		}

		// 4. 获取模型信息
		ret = AX_ENGINE_GetIOInfo(m_handle, &m_io_info);
		if (ret) {
			fprintf(stdout, "AX_ENGINE_GetIOInfo fail, ret = 0x%x\n", ret);
			goto end;
		}

		// 5. 准备 io 数据
		ret = middleware::prepare_io(m_io_info, &m_io_data, std::make_pair(AX_ENGINE_ABST_DEFAULT, AX_ENGINE_ABST_CACHED));
		if (ret) {
			fprintf(stdout, "prepare_io fail, ret = 0x%x\n", ret);
			goto end;
		}

		m_h = YOLO11_IMG_H;
		m_w = YOLO11_IMG_W;

		return ret;
	end:
		AX_ENGINE_DestroyHandle(m_handle);
		return -1;
	}

	int run_model(const std::vector<uint8_t> &data)
	{
		int ret = 0;

		// 6. 添加输入数据
		ret = middleware::push_input(data, &m_io_data, m_io_info);
		if (ret) {
			fprintf(stdout, "push_input fail, ret = 0x%x\n", ret);
			return ret;
		}

		// 7. 执行推理任务
		ret = AX_ENGINE_RunSync(m_handle, &m_io_data);
		if (ret) {
			fprintf(stdout, "AX_ENGINE_RunSync fail, ret = 0x%x\n", ret);
			return ret;
		}

		return 0;
	}

	int destroy_model(void)
	{
		middleware::free_io(&m_io_data);
		return AX_ENGINE_DestroyHandle(m_handle);
	}

	void post_process(const cv::Mat &mat)
	{
		std::vector<detection::Object> proposals;
		std::vector<detection::Object> objects;

		for (int i = 0; i < (int)m_io_info->nOutputSize; ++i) {
			auto feat_ptr  = (float *)m_io_data.pOutputs[i].pVirAddr;
			int32_t stride = (1 << i) * 8;
			detection::generate_proposals_yolov8_native(stride, feat_ptr, PROB_THRESHOLD, proposals, m_w, m_h, NUM_CLASS);
		}

		detection::get_out_bbox(proposals, objects, NMS_THRESHOLD, m_h, m_w, mat.rows, mat.cols);

		detection::draw_objects(mat, objects, CLASS_NAMES, "yolo11_out");
	}

private:
	AX_ENGINE_HANDLE m_handle;
	AX_ENGINE_IO_INFO_T *m_io_info;
	AX_ENGINE_IO_T m_io_data;
	unsigned int m_w;
	unsigned int m_h;
};

void *ax_yolo11(void *arg)
{
	// 0. get app args, can be removed from user's app
	std::string model_file = "/opt/yolo11x.axmodel"; // 模型文件
	std::string image_file = "/opt/ssd_horse.jpg";   // 图片文件

	// 2. read image & resize & transpose
	std::vector<uint8_t> image(YOLO11_IMG_H * YOLO11_IMG_W * 3, 0);
	cv::Mat mat = cv::imread(image_file);
	if (mat.empty()) {
		fprintf(stderr, "Read image failed.\n");
		return NULL;
	}
	common::get_input_data_letterbox(mat, image, YOLO11_IMG_H, YOLO11_IMG_W);

	CBoxYolo11 yolo;
	yolo.load_model(model_file);
	yolo.run_model(image);
	fprintf(stdout, "--------------------------------------\n");
	yolo.post_process(mat);
	fprintf(stdout, "--------------------------------------\n");
	yolo.destroy_model();

	pthread_exit(NULL);
}

#endif
