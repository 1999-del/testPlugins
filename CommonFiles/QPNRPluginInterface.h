#pragma once
/****************************************************************************
 * @file    : QPNRPluginInterface.h
 * @version : 1.0.0
 * @author  : Xi Yuyang
 * @date    : 2024-02-26
 * @brief   : 不同项目的板号组成规则不一样; 即便是同一个项目，不同点位板号组成
 *            方式也可能存在很大差异，导致将OCR识别结果解析为正确的板号是一种"业
 *            务"需求。在不影响框架本身的情况下，采用插件的方式。每个点位加载各
 *            自的插件处理解析业务。
 * @todo    :
 * @note    :
 *             完成日期: 2024-12-01, 引入信号槽机制, 测试未通过, Xi Yuyang
			   末次修改: 2024-12-02, 去除信号槽机制, Xi Yuyang
			   末次修改: 2024-12-23, 细化为板号解析与网络通信, Xi Yuyang

 *----------------------------------------------------------------------------
 *                           Change History
 *----------------------------------------------------------------------------
 * Date        | Version    | Author         | Description
 *----------------------------------------------------------------------------
 * 2024-11-30  | 1.0.0      | Xi Yuyang      | 板号识别插件接口, 主程序与业务解耦
 * 2024-12-23  | 1.0.1      | Xi Yuyang      | 作为底层接口, 细分为板号解析与网络通信;
 *****************************************************************************/

#include <QObject>
#include <QtPlugin>

#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>

#include "OCResult.h"
#include "lib_opencv.h"
#include "RecognitionNode.h"

constexpr auto QPNR_PLUGIN_INTERFACE_VERSION = 1;

namespace xiffe
{
	namespace plugins
	{
		namespace xcv
		{
			namespace ocr
			{
				struct QPluginMetadata
				{
					QString Name;
					QString Configs;
					QString Author = "XiffeVision";
					QString Description = "DeepOCR插件接口.";
					QString VersionString = "1.0.0";

					QPluginMetadata(
						const QString& name,                                   //
						const QString& cfg,
						const QString& author,                                 //
						const QString& description,                            //
						const QString& versionString)
						: Name(name),                                          //
						Configs(cfg),
						Author(author),                                        //
						Description(description),                              //
						VersionString(versionString)                           //
					{};
					QPluginMetadata() {};
				};

				class QPNRPluginInterface
				{
				public:
					virtual ~QPNRPluginInterface() = default;
					const int QPNRPluginInterfaceVersion = QPNR_PLUGIN_INTERFACE_VERSION;
					// 子类中必须包含QPluginMetadata成员, 并赋值QPluginMetadata.Name, 且Name必须与插件工程
					// 生成的插件名相同
					virtual const QPluginMetadata getMetadata() = 0;
					// 加载具体解析的规则: 目前就是JSON;
					virtual bool initialize(const QString& cfg_file) = 0;
					//// 根据规则，解析出每个通道中包含的板号;
					//// !*
					//// !* 必须完成的工作: 板号解析, 并给出识别分类: 可信、可疑、错误!
					//// !* 原始识别结果的文本绘制
					//// !*
					//// 1. 对于多行字符中只取一行的场景(营口预堆垛、鄂钢修磨、建龙圆坯):
					////    根据板号构成规则、特征(长度、特殊字符等)、识别概率筛选出且只保留板号行;
					////    并且予以必要的纠错!
					//// 2. 对于多行且都是板号的场景(南钢垛板台): 
					////    过滤掉非感兴趣的板号, 并且予以必要的纠错!
					//// 3. 对于单行的母板号或子板号, 剔除干扰项, 予以必要的纠错!
					//// 
					//// @param: 
					//// @channelResults: 板号识别主程序传入的单个通道原始识别结果, 本接口剔除、纠错后返回;
					//// @ptrPostProc: 过滤规则;
					//// @retImg: 绘制的原始识别结果; ptrPostProc中m_drawRoText用于判断是否绘制倾斜文本;
					//virtual bool parseSingleChannelPNRResults(std::vector<OCRResult>& channelResults, Postprocess* ptrPostProc, cv::Mat& retImg) = 0;
					//// 
					//// 将各个通道的板号结果整合为最终该点位的识别结果!
					//// @param:
					//// @posResults: 输出, 单个点位最终组合的结果;
					//// @vecChannelResults: 输入, 多个通道的识别结果; 
					//// @ptrPostProc: 多个通道之间的映射关系;
					//virtual bool parseMultiChannelPNRResults(std::vector<OCRResult>& posResults, std::vector<std::vector<OCRResult>*>& vecChannelResults, std::vector<Postprocess*>& ptrPostProc) = 0;

				protected:
					QPNRPluginInterface() {};
				};
			}
		}
	}
}

#define PNRPluginInterface_iid "xiffevision.ocr.PNRPluginInterface"
Q_DECLARE_INTERFACE(xiffe::plugins::xcv::ocr::QPNRPluginInterface, PNRPluginInterface_iid)