#pragma once
/*
 * 一个项目可以有多个识别点位, 每个识别点位可以有多个识别相机;
 * 识别点位从0开始索引;
 * 相机号也从0开始索引;
 */
#include <string>
#include <vector>
#include "Calibrator.h"

enum EM_TRIGGER_TYPE
{
	EM_TRIG_UNKNOWN = -1,
	// 内触发: 检测感兴趣的目标, 当目标出现在参考区域内则触发识别
	EM_TRIG_INNER = 0,
	// IO板触发, 收到IO信号就拍一帧识别(后续可能去掉IO板, 看稳定性吧)
	EM_TRIG_EXTERN_IO,
	// 收到IO信号, 开启内部检测触发流程!
	EM_TRIG_INNERUIO,
	// TCP触发, 在合适的时机PLC给出识别信号
	EM_TRIG_EXTERN_TCP,

};

enum EM_TRIGGER_EDGE
{
	EM_TRIG_FALLING = 0,
	EM_TRIG_RISING
};

enum EM_DISTANCE_TYPE
{
	// X 距离
	EM_DIS_L1_X = 0,
	// Y 距离
	EM_DIS_L1_Y,
	// L2距离
	EM_DIS_L2
};

typedef struct tagReprojection
{
	bool enable = false;
	std::vector<double> params;
} Reprojection;

typedef struct tagOCRModel {
	bool m_bDoDetection = true;
	bool m_bDoClassification = false;
	bool m_bDoRecognition = true;
	std::string m_strDetCfgFile;
	std::string m_strRecCfgFile;
	std::string m_strClsCfgFile;
} OCRModel;

typedef struct tagCalibration {
	bool m_bDoCalibration = false;
	CCalibrator m_calibrator;
	std::string m_strCaliFile;
}Calibration;

typedef struct tagPreprocess {
	Calibration m_cali;
	bool m_bDoUpsidedown = false;
	bool m_bAutoILLumin = false;
	bool m_bEnhanceContrast = false;
	bool m_PeekLatestFrame = false;
} Preprocess;

// 后处理
typedef struct tagPostprocess
{
	std::string m_strPostCfg;

	float m_ValidTextScore = 0.1;
	// Aspect Ratio
	float m_fAR = 2.5;
	float m_fARDelta = 8;
	// 方向角; 
	float m_fAngle = 0;
	float m_fAngleDelta = 5;
	// 面积; 最小值(辊道上的号);
	long long m_nArea = 10000;
	long long m_nAreaDelta = 0;
	// 
	int  m_nPNLength = 10;
	bool m_drawRoText = false;
	// 
	// std::vector<cv::point> m_polygon;
	// cv::cv::pointPolygonTest->1(轮廓内), 0(轮廓上), -1(轮廓外)
	// 
	cv::Rect m_Rect;
	// 
	// 多通道的临时做法. 最佳做法是拼接. 此拼接也并非真的要拼接
	// 仅仅需要计算映射关系, 然后对各个通道检测到的目标进行映射
	// 看是否与重合即可.
	// 
	Reprojection m_reprojection;

} Postprocess;
// 
// 
// 如果把采集直接集成到主程序, 直接处理帧, 可以减少内存拷贝, 
// 提升系统负载能力.
// 
// 
typedef struct tagChannelNode {

	std::string m_strPositionName;
	int m_nPositionIdx = 0;
	// 本点位的通道索引
	int m_nChannelIdx = 0;
	// 接入本服务器的全局相机ID索引
	int m_nCamIdx = 0;
	std::string m_strCamIP;
	unsigned short m_nCamPort = 37777;
	std::string m_strUserName = "admin";
	std::string m_strPassword = "dh123654";
	Preprocess m_preproc;
	OCRModel m_ocrModel;
	Postprocess m_postproc;
} ChannelNode;
// 
// 未来可能舍弃!
typedef struct tagIOTrigger
{
	int m_nChannelIdx = -1;
	int m_nTaskInterval = 50;
	std::string m_strIOCfg;
} IOTrigger;

typedef struct tagInnerTrigger
{
	std::vector<int> m_vecChannel{ 0 };
	bool m_bShowTracking = false;
	int m_nTriggerWorker = 1;
	int m_nTaskInterval = 20;
	std::string m_strTriggerModel;
} InnerTrigger;

typedef struct tagTargetDistance {
	//
	EM_DISTANCE_TYPE m_emType;
	//
	int m_nReferenceCX = 0;
	//
	int m_nReferenceCY = 0;
	// 距离阈值
	int m_nThreshold = 200;
} TargetDistance;

const double ENABLE_TARGET_AR_FILTER = 1E-5;

typedef struct tagTargetShape {
	// 面积
	size_t m_nAreaMin = 1;
	size_t m_nAreaMax = INT_MAX;
	// 0: 不过滤
	int m_nWidthMin = 0;
	int m_nWidthMax = INT_MAX;
	int m_nHeightMin = 0;
	int m_nHeightMax = INT_MAX;
	float m_fARMin = ENABLE_TARGET_AR_FILTER;
	float m_fARMax = FLT_MAX;
} TatgetShape;

typedef struct tagValidTarget {
	// 有效目标驻留时间: 用于过滤虚假目标
	int m_residence = 0; // 0: 表示立即有效
	// 有效目标消失时间阈值
	int m_disappear = 0; // 0: 表示立即有效
	TargetDistance m_distance;
	TatgetShape m_shape;
} ValidTarget;

typedef struct tagTriggerInfo {

	EM_TRIGGER_TYPE m_emType;
	EM_TRIGGER_EDGE m_emEdge;

	int m_FilterKernel = 5;

	bool m_bHasExternalTCP = true;
	bool m_bHasExternalIO = false;
	bool m_bHasInternal = true;
	bool m_bHasInternalUIO = false;
	//
	InnerTrigger m_inTrigger;
	IOTrigger m_ioTrigger;
	// 放在inTrigger内比较合适？
	ValidTarget m_target;

} RecoTrigger;

typedef struct tagLightCtrl
{
	int mode = 2;
	int chout = -1;
	int chin = -1;
} LightCtrler;
//
// 客户端连接服务端的连接信息
// 其中最重要的是ip:port
typedef struct tagPNRServiceCon
{
	inline std::string&& format()
	{
		/*
		* URL Format
		* tcp://[[username:]password@]host[:port][/db]
		* redis://[[username:]password@]host[:port][/db]
		* unix://[[username:]password@]path-to-unix-domain-socket[/db]
		*
		* NOTE: If your password or username contains '@', or your username
		* contains ':', you cannot construct Redis object with URI. Because
		* redis-plus-plus will incorrectly parse the URI. In this case, you
		* need to use ConnectionOptions to construct Redis object.
		*/
		std::string url = "tcp://";
		if (user.compare("default") != 0) {
			url.append(user);
			url.append(":");
		}
		if (!password.empty()) {
			url.append(password);
			url.append("@");
		}
		url += host;
		if (port != 6379)
		{
			url = ":" + std::to_string(port);
		}
		if (db != 0)
		{
			url = "/" + std::to_string(db);
		}
		url += "?keep_alive=" + keep_alive ? "true" : "false";
		url += "&socket_timeout=" + std::to_string(socket_timeout.count());
		url += "&connect_timeout=" + std::to_string(connect_timeout.count());
		return std::move(url);
	}
	std::string host = "127.0.0.1";
	int port = 6379;
	std::string user = "default";
	std::string password = "";
	std::string path;
	int db = 0;
	bool keep_alive = true;
	std::chrono::milliseconds socket_timeout{ 0 };
	std::chrono::milliseconds connect_timeout{ 0 };
	std::string service_channel;
} PNRServiceCon;

typedef struct tagPluginInfo {
	std::string m_name;
	std::string m_config;
} PluginInfo;

typedef struct tagRecoPositionNode
{
	int m_nPosition = 0;
	int m_nPNLength = 10;
	std::string m_strPositionName;
	PluginInfo m_pluginParser;
	PluginInfo m_pluginNetIO;
	PNRServiceCon m_service;
	// 一个识别点位允许多个通道
	std::vector<ChannelNode> m_vecChannel;
	LightCtrler m_lightCtrl;
	// 一个识别点位只需要1个触发
	RecoTrigger	m_trigger;
} RecoPositionNode;
