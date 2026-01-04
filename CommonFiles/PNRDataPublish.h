#pragma once

#include "OCResult.h"
#include "lib_msgpack.h"

using namespace msgpack;
using namespace xiffe::xcv::xdeepvision::ocr;


#ifndef uchar
#define uchar unsigned char
#endif // !uchar

struct PNRDataPublish {
	/// 识别结果唯一标志, 用于客户端修改之后返回给服务端更新该数据
	// 有问题？ 20241229
	std::string recoid;
	size_t nTimeStampProc = 0;
	int position = 0;
	///  点位识别结果
	std::vector<OCRResult> ocrs;
	std::vector<std::string> files;
	///  多通道
	std::vector<std::vector<uchar>> imgs;
	// 
	MSGPACK_DEFINE(recoid, nTimeStampProc, position, ocrs, files, imgs)
};


