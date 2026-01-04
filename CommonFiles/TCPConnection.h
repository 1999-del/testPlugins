#pragma once
/****************************************************************************
 * @file    : TCPConnection.h
 * @version : 0.2
 * @author  : Xi Yuyang
 * @date    : 2023-08-18
 * @brief   : 对TCP连接的封装. 用法:
 *            1. 通信双方约定通信报文和建立通信的流程, 并为该报文约定一个MsgID作为唯一标识！
 *               1.1 通信报文包含: 1)报文头部; 2) 报文数据部; 3) 报文结束符;
 *                  1.1.1 报文头部:
 *                        - 固定内容与固定长度(34字节);
 *                        - 必须填充本报文的长度字段(长度包含结束符);
 *                        - 必须填充本报文的MsgID字段;
 *                  1.1.2 报文数据部:
 *                        - 通信双方约定报文具体内容;
 *                        - 服务端与客户端通过MsgID可以正确解析该报文;
 *                  1.1.3 报文结束符: 固定为'0x0A';
 *               1.2 客户端主动发起TCPConnection; 如果服务端的连接数小于最大连接数, 则接受该连接。
 *                   此时该连接处于"半连接"状态(服务端并不知道如何解析客户端发来数据, 也不知道该向
 *                   客户端发送什么报文, 服务端始终不会发送数据, 客户端也始终收不到数据), 等客户端
 *                   发送第一条数据报文! 客户端发送数据报文, 并填充发送报文的MsgID 以及报文的长度!
 *                   服务端接收客户端发过来的报文头部, 解析出该消息ID后服务端后才知道如何解析客户端
 *                   发来的报文和向客户端发送报文,此时, 服务端连接进入"全连接"状态;
 *                   发送一次响应报文给客户端,客户端解析正常后 进入"全连接"状态;
 *           2. 一个TCPConnection允许负责多种消息， 服务端开启消息分发机制, 服务端根据不同的消息ID执行
 *           3. 根据不同的消息ID自动解析;
 *           4. 子线程收发.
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
#include <QTcpSocket>
#include <QHostAddress>
#include <QThread>
#include <QTimer>
#include <QDateTime>
#include <QDataStream>
#include <QNetworkProxyFactory>
#include "xiffenet.pb.h"
#include "xiffenet.h"
#include "NetHeader.h"
#include "QMacro.h"
#include "lib_xiffe.h"
#include "lib_protobuf.h"

namespace xiffe
{
	namespace net
	{
		// 服务端允许一个PeerIP发起多个连接， 每个连接各自在子线程中运行，且有自己的事件循环!
		// 每个连接可以处理多个消息, 根据消息头动态解析. 
		// 即 PeerIP:RequestMsgID 是唯一的!
		enum EMConnectionState
		{
			EM_NO_CONNECTION = 0,
			EM_HALF_CONNECTION,
			EM_FULL_CONNECTION
		};

		enum EMConnectionType
		{
			EM_CONNECTION_CLIENT = 0,
			EM_CONNECTION_SERVER
		};

		class QTCPConnection;
		class QTCPConnectionPrivate;
		class QTCPConnectionSocket;

		typedef std::shared_ptr<QTCPConnection> QTCPConnectionPtr;
		typedef google::protobuf::Message GMessage;
		typedef google::protobuf::Descriptor GDescriptor;
		typedef std::shared_ptr<GMessage> GMessagePtr;
		typedef std::function<void(const QByteArray&)> SocketRecvCallback;
		typedef std::function<void(const QTCPConnectionPtr&, const QByteArray&) > TCPMessageCallback;
		typedef std::function<void(const QTCPConnectionPtr&, const GMessagePtr&, const QByteArray&)> ProtobufMessageCallback;

		template<typename To, typename From>
		inline To implicit_cast(From const& f)
		{
			return f;
		}

		template<typename To, typename From>
		inline To down_cast(From* f)
		{
			if (false)
			{
				implicit_cast<From*, To>(0);
			}

#if !defined(NDEBUG) && !defined(GOOGLE_PROTOBUF_NO_RTTI)
			assert(f == NULL || dynamic_cast<To>(f) != NULL);  // RTTI: debug mode only!
#endif
			return static_cast<To>(f);
		}

		// 
		template<typename T>
		inline T* get_pointer(const std::shared_ptr<T>& ptr)
		{
			return ptr.get();
		}

		template<typename T>
		inline T* get_pointer(const std::unique_ptr<T>& ptr)
		{
			return ptr.get();
		}

		// Adapted from google-protobuf stubs/common.h
		template<typename To, typename From>
		inline std::shared_ptr<To> down_pointer_cast(const std::shared_ptr<From>& f) {
			if (false)
			{
				implicit_cast<From*, To*>(0);
			}

#ifndef NDEBUG
			assert(f == NULL || dynamic_cast<To*>(get_pointer(f)) != NULL);
#endif
			return ::std::static_pointer_cast<To>(f);
		}

		// 把原始QByteArray解析成google::probuf::Message
		// 
		// 
		// struct ProtobufTransportFormat
		// {
		// }
		// TCPServer实例中把此对象QProtobufCodec::onMessage注册给TCPConnection;
		// TCPConnection::onReadyRead中解析到完整的包后调用QProtobufCodec::onMessage()
		// 解析成GMessagePtr; 解析成功再调用ProtobufDispatcher::onProtobufMessage
		// 业务层需要根据需要向ProtobufDispatcher注册对应的消息处理函数！！！
		// 
		class QProtobufCodec
		{

		public:
			enum ErrorCode
			{
				kNoError = 0,
				kInvalidLength,
				kCheckSumError,
				kInvalidNameLen,
				kUnknownMessageType,
				kParseError,
			};



			typedef std::function<void(const QTCPConnectionPtr&, const QByteArray&, ErrorCode)> ErrorCallback;

			// 
			explicit QProtobufCodec(const ProtobufMessageCallback& messageCb)
				: messageCallback_(messageCb)
				, errorCallback_(defaultErrorCallback)
			{

			}

			QProtobufCodec(const ProtobufMessageCallback& messageCb, const ErrorCallback& errorCb)
				: messageCallback_(messageCb)
				, errorCallback_(errorCb)
			{

			}
			// 底层socket接收到网络包后，解包为gpb::Message; 再回调messageCallback_
			// 目前解包永远是失败的!
			void onMessage(const QTCPConnectionPtr& ptrConn, const QByteArray& rawBytesBuffer);

			void send(const QTCPConnectionPtr& ptrConn, const GMessage& message)
			{
				QByteArray buf;
				fillEmptyBuffer(buf, message);
				//ptrConn->send(buf);
			}

			static const std::string& errorCodeToString(ErrorCode errorCode);
			static void fillEmptyBuffer(QByteArray& buf, const GMessage& message);
			static GMessage* createMessage(const std::string& type_name);

		private:
			static void defaultErrorCallback(const QTCPConnectionPtr& ptrConnection, const QByteArray& buf, ErrorCode errCode);

			ProtobufMessageCallback messageCallback_;
			ErrorCallback errorCallback_;
		};

		class TCPCallback
		{
		public:
			virtual void onMessage(const QTCPConnectionPtr& ptrConnection, const GMessagePtr& ptrMessage, const QByteArray& rawBuf) = 0;
		protected:
			TCPCallback() = default;
			virtual ~TCPCallback() = default;
		private:
			TCPCallback(const TCPCallback& rth) = delete;
			TCPCallback& operator=(const TCPCallback& rth) = delete;
		};

		template <typename T>
		class TCPCallbackT : public TCPCallback
		{
			static_assert(std::is_base_of<GMessage, T>::value,
				"T must be derived from gpb::Message.");
		public:
			typedef std::function<void(const QTCPConnectionPtr&, const std::shared_ptr<T>&, const QByteArray&)>  ProtobufMessageTCallback;

			TCPCallbackT(const ProtobufMessageTCallback& callback)
				: callback_(callback)
			{

			}

			void onMessage(const QTCPConnectionPtr& conn, const GMessagePtr& message, const QByteArray& rawBuf) override
			{
				std::shared_ptr<T> concrete = down_pointer_cast<T>(message);
				assert(concrete != NULL);
				callback_(conn, concrete, rawBuf);
			}

		private:
			ProtobufMessageTCallback callback_;
		};

		class QProtobufDispatcher
		{
		public:
			/*typedef std::function<void(const QTCPConnectionPtr&, const GMessagePtr& message)> ProtobufMessageCallback;*/

			explicit QProtobufDispatcher(const ProtobufMessageCallback& defaultCb)
				: defaultCallback_(defaultCb)
			{
			}

			void onProtobufMessage(const QTCPConnectionPtr& conn, const GMessagePtr& message, const QByteArray& rawBuf) const
			{
				CallbackMap::const_iterator it = callbacks_.find(message->GetDescriptor());
				if (it != callbacks_.end())
				{
					it->second->onMessage(conn, message, rawBuf);
				}
				else
				{
					defaultCallback_(conn, message, rawBuf);
				}
			}

			template<typename T>
			void registerMessageCallback(const typename TCPCallbackT<T>::ProtobufMessageTCallback& callback)
			{
				std::shared_ptr<TCPCallbackT<T> > pd(new TCPCallbackT<T>(callback));
				callbacks_[T::descriptor()] = pd;
			}

		private:
			typedef std::map<const GDescriptor*, std::shared_ptr<TCPCallback> > CallbackMap;
			CallbackMap callbacks_;
			ProtobufMessageCallback defaultCallback_;
		};
		// 使用时必须以std::shared_ptr管理, 即：
		// std::shared_ptr<QTCPConnection> = std::make_shared<QTCPConnection>(paramlist);
		// std::enable_shared_from_this 允许成员函数把this指针传递出去！
		class QTCPConnection : public QObject, public std::enable_shared_from_this<QTCPConnection>
		{
			Q_OBJECT
		public:
			// 用于 Server
			explicit QTCPConnection(qintptr ptrSocketDescriptor,
				const TCPMessageCallback& rawMsgCallback = nullptr, bool bKeepAlive = true, QObject* parent = nullptr);
			// 用于Client
			explicit QTCPConnection(quint16 clientPort = 0,
				const TCPMessageCallback& rawMsgCallback = nullptr, bool bKeepAlive = true, QObject* parent = nullptr);

			~QTCPConnection();
			// 
			void setTCPMessageCallback(const TCPMessageCallback& rawMsgCallback);
			// 
			QString peerAddress();
			quint16 peerPort();
			QString localAddress();
			quint16 localPort();
			// 
			EMConnectionState connectionState();
			// 死链检测时间阈值, 默认10s无新数据到达则认为是死链, 自动清理资源
			void setBadConnectionTimeThreshold(int seconds);
			const qintptr socketDescriptor() const;

		signals:
			// 作为客户端使用
			void connectToHost(const QHostAddress& address, quint16 port, QIODevice::OpenMode mode = QIODevice::ReadWrite);
			void disconnectFromHost();

			void startSendTimed(const QByteArray* sendBuffer, int ms = 100);
			void stopSendTimed();
			// 单次发送, 直接准备好数据
			void send(const QByteArray* sendBuf);
			// 阻塞接口
			void bsend(const QByteArray* sendBuf);
			//	
			void sigConnectionStatus(QTCPConnectionPtr thisConnection, EMConnectionState connState, QPrivateSignal = QPrivateSignal());
		signals:
			void start();
		protected:
			void onNewConnectionPrivate();
			void onBadConnectionPrivate();
			void onFullConnectionPrivate();
			// 作为SocketRecvCallback传递给QTCPConnectionPrivate, 并在TCPConnectionSocket中接收到完整的包后回调！
			// 在此中调用Server传入的回调: QProtobufCodec::onMessage
			void onSocketRecv(const QByteArray& netRecvBytes);
			// callback 功能可根据具体业务定制!
			TCPMessageCallback     TCPMessageCallback_;
		protected:
			QThread* m_workThread;
			QTCPConnectionPrivate* m_connection;

			DISABLE_COPY_AND_ASSIGN(QTCPConnection)

		};


		class QTCPConnectionPrivate : public QObject
		{
			Q_OBJECT
		public:
			explicit QTCPConnectionPrivate(SocketRecvCallback socketRecvCallback,
				qintptr ptrSocketDescriptor, bool bKeepAlive, QObject* parent = nullptr);

			explicit QTCPConnectionPrivate(SocketRecvCallback socketRecvCallback,
				quint16 clientPort, bool bKeepAlive, QObject* parent = nullptr);

			~QTCPConnectionPrivate();
		protected:
			// 
			void run();
			// 
			void startSendTimed(const QByteArray* sendBuffer, int ms);
			void stopSendTimed();
			void send(const QByteArray* sendBuffer);
			void onSocketStateChanged(QTcpSocket::SocketState connectState);
		signals:
			// 连接状态: 未连接(链路未连接), 半连接(链路已连接, 但收发数据未确定), 全连接(链路已连接, 收发数据已确认)
			void sigNewConnection(QPrivateSignal = QPrivateSignal());
			void sigBadConnection(QPrivateSignal = QPrivateSignal());
			void sigFullConnection(QPrivateSignal = QPrivateSignal());
			// 客户端
			void connectToHost(const QHostAddress& address, quint16 port, QIODevice::OpenMode mode);
			void disconnectFromHost();
		protected:
			virtual void onReadyRead();
			bool writeRawBytes();
			bool writeRawBytes(const QByteArray* rawBytesSend);

		protected:
			friend class QTCPConnection;

			SocketRecvCallback socketRecvCallback_;

			QTcpSocket* m_socket;
			QTimer* m_tmConnectionWatcher;
			QTimer* m_tmSendTimed;
			bool    m_bTimedSending;
			EMConnectionType m_emConnectionType;

			EMConnectionState m_emConnectionState;

			qintptr      m_socketDescriptor;
			QString      m_peerIP;
			quint16      m_peerPort;
			QString      m_localIP;
			quint16      m_localPort;

			QByteArray   m_netRecvBuffer;
			QByteArray* m_netSendBuffer;

			std::atomic<size_t> m_badConnectionThreshold;
			std::atomic_bool m_bEnableSendTimed;
			std::atomic<size_t> m_badConnectionTime;

			DISABLE_DEFAULT_CONSTRUCTOR(QTCPConnectionPrivate)
				DISABLE_COPY_AND_ASSIGN(QTCPConnectionPrivate)
		};

	}
}
