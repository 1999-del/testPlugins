#pragma once
/****************************************************************************
 * @file    : TCPClient.h
 * @version : 1.0.0
 * @author  : Xi Yuyang
 * @date    : 2023-09-21
 * @brief   : 一个客户端对应一个连接! 允许重连机制！
 * @todo    :
 * @note    :
 *----------------------------------------------------------------------------
 *                           Change History
 *----------------------------------------------------------------------------
 * Date        | Version    | Author         | Description
 *----------------------------------------------------------------------------
 *             |            |                |
 *****************************************************************************/
#include <QObject>
#include "TCPConnection.h"

namespace xiffe
{
	namespace net
	{
		class TCPClient : public QObject
		{
			Q_OBJECT

		public:
			TCPClient(QString strClientName, WriteWarningFunc pWarningFunc = nullptr, void* pContext = nullptr, QObject* parent = nullptr);
			virtual~TCPClient();
		public:
			// 
			void bind(quint16 port = 0);

			void connectToHost(quint16 serverPort, QString serverIP);
			void disConnectFromHost();
			bool send(const QByteArray* rawByteArray);
			bool send_and_wait(const QByteArray* rawByteArray);
			// 
			void onUnknownMessage(const QTCPConnectionPtr& ptrTCPConnection, const GMessagePtr& message, const QByteArray& rawBuffer);
			//
			void setWarningFunc(const WriteWarningFunc pWarningFunc, void* pContext);
			template<typename T>
			void registerMessageCallback(const typename TCPCallbackT<T>::ProtobufMessageTCallback& callback)
			{
				diapatcher_.registerMessageCallback<T>(callback);
			}
			QString clientName();
		signals:
			// 主界面显示黄色, 插入已连接IP列表, 并显示黄色;
			void sigNewConnection(QTCPConnectionPtr ptrTCPConnection);
			// 主界面踢掉, 连接IP, 清理掉关联Widget
			void sigBadConnection(QTCPConnectionPtr ptrTCPConnection);
			// 主界面显示绿色, 对应到列表Item, 显示绿色, 创建并关联Widget用于刷新数据!
			void sigFullConnection(QTCPConnectionPtr ptrTCPConnection);
		protected:
			void setMessageCallback(const TCPMessageCallback& messageCall);
			void onConnectionStatus(QTCPConnectionPtr ptrTCPConnection, EMConnectionState connState);
			void tryReconn();
			void setReConnectionTimeout(int ms = 10000);

		protected:
			WriteWarningFunc writeWarning;
			TCPMessageCallback messageCall_;
			void* m_pContext;
			QTimer* m_tmTryReconn;
			QProtobufDispatcher diapatcher_;
			QProtobufCodec codec_;
			QString m_strClientName;
			quint16 m_serverPort;
			QString m_serverIP;
			quint16 m_clientPort;
			bool m_bConnected;
			bool m_bNeedReconn;
			xiffe::net::QTCPConnectionPtr m_ptrConnection;
		};
	}
}
