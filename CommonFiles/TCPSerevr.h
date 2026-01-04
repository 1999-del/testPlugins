#pragma once
/****************************************************************************
 * @file    : TCPSerevr.h
 * @version : 1.0.0
 * @author  : Xi Yuyang
 * @date    : 2023-08-13
 * @brief   : TCP多线程服务端, 业务无关类！具体服务需要在业务层实现！
 *            1. 事件驱动! 一般而言, 客户端不请求，则服务端不响应!
 *            2. 服务端与客户端之间的连接被抽象为QTCPConnection; QTCPConnection有三
 *            种状态: 无连接，半连接， 全连接!
 *            3. 服务端监听来自客户端的连接请求，当新的连接请求到达且连接数小于服务
 *            端允许的最大连接数，则接受该请求，此时连接处于半连接状态; 客户端应
 *            该通过该连接主动向服务端发数据，客户端不请求，服务端不响应！
 *            4. 死链检测！默认1分钟内服务端未收到数据，则踢掉该链接!
 *            5. 同一个连接允许收发多种消息, 服务端通过消息路由执行不同的响应(业务层实现)
 *            6. 如5描述的那样, 一个服务端允许收发多种消息，但收发哪几种消息是已经知晓的;
 *				 服务端监听指定端口, 则该端口就是用于收发指定几类消息的!
 *            7. 如非必要, 每个连接全双工!	非要做双"回线"也不是不可以。
 *
 *
 * @todo    :
 * @note    :
 *----------------------------------------------------------------------------
 *                           Change History
 *----------------------------------------------------------------------------
 * Date        | Version    | Author         | Description
 *----------------------------------------------------------------------------
 *             |            |                |
 *****************************************************************************/

#include <QTcpServer>
#include <QSet>
#include "QMacro.h"
#include "TCPConnection.h"

 // 多线程TCP服务器
namespace xiffe {
	namespace net {

		typedef QMap<qintptr, QTCPConnectionPtr> ConnectionMap;

		class TCPSerevr : public QTcpServer
		{
			Q_OBJECT

		public:
			TCPSerevr(QString strServerName, WriteWarningFunc pWarningFunc = nullptr, void* pContext = nullptr, QObject* parent = nullptr);
			virtual ~TCPSerevr();
			void setWarningFunc(const WriteWarningFunc pWarningFunc, void* pContext);
			void setMaxConnections(int numConnections);
			int maxConnections();
			bool openServer(quint16 listenPort = 0, const QHostAddress& address = QHostAddress::AnyIPv4);
			void closeServer();
			bool isOpend();
			// 
			QString serverName();
			// 
			ConnectionMap& connections() {
				return m_Connections;
			}

			template<typename T>
			void registerMessageCallback(const typename TCPCallbackT<T>::ProtobufMessageTCallback& callback)
			{
				diapatcher_.registerMessageCallback<T>(callback);
			}

		signals:
			void sigOpenStatus(QString serverIP, quint16 serverPort, bool bOpened);
			// 主界面显示黄色, 插入已连接IP列表, 并显示黄色;
			void sigNewConnection(QTCPConnectionPtr ptrTCPConnection);
			// 主界面踢掉, 连接IP, 清理掉关联Widget
			void sigBadConnection(QTCPConnectionPtr ptrTCPConnection);
			// 主界面显示绿色, 对应到列表Item, 显示绿色, 创建并关联Widget用于刷新数据!
			void sigFullConnection(QTCPConnectionPtr ptrTCPConnection);
		protected:
			// 
			void setMessageCallback(const TCPMessageCallback& messageCall);
			void onUnknownMessage(const QTCPConnectionPtr& ptrTCPConnection, const GMessagePtr& message, const QByteArray& rawBuffer);

			void kickoff(QTCPConnectionPtr ptrTCPConnection);
			void closeClientConnections();
			void onConnectionStatus(QTCPConnectionPtr ptrTCPConnection, EMConnectionState connState);
			// 具体服务中需要设置是否;
			// ptrSocketDescriptor 是底层API Accept一个连接请求并返回一个套接字句柄; 
			// incomingConnection的默认实现是new 一个
			virtual void incomingConnection(qintptr ptrSocketDescriptor) override;
		protected:
			WriteWarningFunc writeWarning;
			TCPMessageCallback messageCall_;
			void* m_pContext;
			QProtobufDispatcher diapatcher_;
			QProtobufCodec codec_;
			bool    m_bOpened;
			quint16 m_serverPort;
			QString m_serverIP;
			QString m_serverName;
			// 
			int                      m_nMaxConnection;
			// 工作连接: 即可接收，又可发送; 如果没有特殊声明, 服务端不会主动向客户端发送!
			ConnectionMap m_Connections;

			DISABLE_DEFAULT_CONSTRUCTOR(TCPSerevr)
				DISABLE_COPY_AND_ASSIGN(TCPSerevr)
		};

	}
}
