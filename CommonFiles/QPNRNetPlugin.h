#pragma once
/****************************************************************************
 * @file    : QPNRNetPlugin.h
 * @version : 1.0.0
 * @author  : Xi Yuyang
 * @date    : 2024-12-23
 * @brief   : 网络插件接口。用于剥离通信业务与DeepOCR.
 * @todo    : 插件订阅DeepOCR板号服务，获取完整的板号结果后再按照具体业务把数据
 *            转发给业务应用.
 * @note    :
 *----------------------------------------------------------------------------
 *                           Change History
 *----------------------------------------------------------------------------
 * Date        | Version    | Author         | Description
 *----------------------------------------------------------------------------
 *             |            |                |
 *****************************************************************************/
#include <QJsonValue>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include "lib_msgpack.h"
#include "QMSGSubscriber.h"
#include "QPNRPluginInterface.h"

namespace xiffe::plugins::xcv::ocr {

	class QPNRNetPlugin : public QPNRPluginInterface {
	public:
		virtual ~QPNRNetPlugin() = default;
		// 子类中必须包含QPluginMetadata成员, 并赋值QPluginMetadata.Name, 且Name必须与插件工程
		// 生成的插件名相同
		virtual const QPluginMetadata getMetadata() = 0;
		// 加载具体解析的规则: 目前就是JSON;
		virtual bool initialize(const QString& cfg_file) = 0;
	};
}