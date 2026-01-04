#include "TCPConnection.h"

namespace xiffe
{
	namespace net {

		void QProtobufCodec::onMessage(const QTCPConnectionPtr& ptrConn, const QByteArray& rawBytesBuffer)
		{
			// 创建 Message, 并且把Message信号发送出去发送出去
			const NetMsgHeader* pMsgHeader = reinterpret_cast<const NetMsgHeader*>(rawBytesBuffer.data());
			std::string msg_type = pMsgHeader->MsgID;
			int msgLen = FromBigEndian<int>(pMsgHeader->MsgSize);
			ErrorCode errCode = kNoError;
			GMessage* pMsg = createMessage(msg_type);
			if (pMsg)
			{
				GMessagePtr MsgPtr(pMsg);
				messageCallback_(ptrConn, MsgPtr, rawBytesBuffer);
				//const char* data = rawBytesBuffer.data() + NET_MSG_HEADER_SIZE;
				//int dataLen = msgLen - NET_MSG_HEADER_SIZE - NET_MSG_TERMINATOR_SIZE;
				//if (MsgPtr->ParseFromArray(data, dataLen))
				//{
				//	// 尚未成功! 发送方必须SerializeToArray才行!
				//	messageCallback_(ptrConn, MsgPtr);
				//}
				//else
				//{
				//	errCode = kParseError;
				//	errorCallback_(ptrConn, rawBytesBuffer, errCode);
				//}
			}
			else
			{
				errCode = kUnknownMessageType;
				errorCallback_(ptrConn, rawBytesBuffer, errCode);
			}
		}

		const std::string& QProtobufCodec::errorCodeToString(ErrorCode errorCode)
		{
			static std::string errstr;
			static std::map<ErrorCode, std::string> errMsg{
				{ErrorCode::kNoError, std::string("NoError")},
				{ErrorCode::kInvalidLength, std::string("InvalidLength")},
				{ErrorCode::kInvalidNameLen,std::string("InvalidNameLen")},
				{ErrorCode::kCheckSumError, std::string("CheckSumError")},
				{ErrorCode::kParseError,std::string("ParseError") },
				{ErrorCode::kUnknownMessageType, std::string("UnknownMessageType")}
			};
			errstr = errMsg[errorCode];
			if (errstr.empty())
			{
				errstr = "UnknownError";
			}
			return errstr;
		}


		void QProtobufCodec::fillEmptyBuffer(QByteArray& buf, const GMessage& message)
		{

		}

		GMessage* QProtobufCodec::createMessage(const std::string& type_name)
		{
			GMessage* message = nullptr;
			const GDescriptor* descriptor =
				google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(type_name);
			if (descriptor)
			{
				const GMessage* prototype =
					google::protobuf::MessageFactory::generated_factory()->GetPrototype(descriptor);
				if (prototype)
				{
					message = prototype->New();
				}
			}
			return message;
		}

		void QProtobufCodec::defaultErrorCallback(const QTCPConnectionPtr& ptrConnection, const QByteArray& buf, ErrorCode errCode)
		{
			std::cout << "QProtobufCodec::defaultErrorCallback - " << errorCodeToString(errCode);
			if (ptrConnection && ptrConnection->connectionState() != EM_NO_CONNECTION)
			{
				ptrConnection->disconnectFromHost();
			}
		}

		QTCPConnectionPrivate::QTCPConnectionPrivate(SocketRecvCallback socketRecvCallback, qintptr ptrSocketDescriptor,
			bool bKeepAlive, QObject* parent /*= nullptr*/)
			: m_socketDescriptor(ptrSocketDescriptor)
			, socketRecvCallback_(socketRecvCallback)
			, m_emConnectionType(EMConnectionType::EM_CONNECTION_SERVER)
			, m_emConnectionState(EM_NO_CONNECTION)
			, m_netSendBuffer(nullptr)
			, m_tmConnectionWatcher(nullptr)
			, m_tmSendTimed(nullptr)
			, m_bTimedSending(false)
			, m_socket(nullptr)

			, m_badConnectionTime(0)
			, m_badConnectionThreshold(bKeepAlive ? ULLONG_MAX : 60)
			, m_bEnableSendTimed(false)
			, m_peerPort(0)
			, m_peerIP("0.0.0.0")
			, m_localIP("0.0.0.0")
			, m_localPort(0)
			, QObject(parent)

		{
			//qThreadID();
			qRegisterMetaType<QHostAddress>("QHostAddress");
			qRegisterMetaType<QIODevice::OpenMode>("QIODevice::OpenMode");
			qRegisterMetaType<QAbstractSocket::SocketState>("QAbstractSocket::SocketState");
		}

		QTCPConnectionPrivate::QTCPConnectionPrivate(SocketRecvCallback socketRecvCallback, quint16 clientPort,
			bool bKeepAlive,
			QObject* parent /*= nullptr*/)
			: m_socketDescriptor(INVALID_SOCKET)
			, socketRecvCallback_(socketRecvCallback)
			, m_emConnectionType(EMConnectionType::EM_CONNECTION_CLIENT)
			, m_emConnectionState(EM_NO_CONNECTION)
			, m_netSendBuffer(nullptr)

			, m_tmConnectionWatcher(nullptr)
			, m_tmSendTimed(nullptr)
			, m_bTimedSending(false)
			, m_socket(nullptr)

			, m_badConnectionTime(0)
			, m_badConnectionThreshold(bKeepAlive ? ULLONG_MAX : 60)
			, m_bEnableSendTimed(false)
			, m_peerPort(0)
			, m_peerIP("0.0.0.0")
			, m_localIP("0.0.0.0")
			, m_localPort(clientPort)
			, QObject(parent)
		{
			//qThreadID();
			qRegisterMetaType<QHostAddress>("QHostAddress");
			qRegisterMetaType<QIODevice::OpenMode>("QIODevice::OpenMode");
			qRegisterMetaType<QAbstractSocket::SocketState>("QAbstractSocket::SocketState");
		}

		QTCPConnectionPrivate::~QTCPConnectionPrivate()
		{
			//qThreadID();
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			qInfo().noquote() << dtStr << "QTCPConnectionPrivate::~QTCPConnectionPrivate()!";
			if (m_socket)
			{
				m_socket->disconnectFromHost();
				delete m_socket;
				m_socket = nullptr;
			}

			if (m_tmSendTimed)
			{
				m_tmSendTimed->stop();
				delete m_tmSendTimed;
				m_tmSendTimed = nullptr;
			}

			if (m_tmConnectionWatcher)
			{
				m_tmConnectionWatcher->stop();
				delete m_tmConnectionWatcher;
				m_tmConnectionWatcher = nullptr;
			}
		}

		void QTCPConnectionPrivate::run()
		{
			//qThreadID();
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			try
			{
				qInfo().noquote() << dtStr << "Create TCP socket ";
				m_socket = new QTcpSocket();
				qInfo().noquote() << "Successfully!";

				if (m_emConnectionType == EM_CONNECTION_SERVER) {
					bool bConnected = m_socket->setSocketDescriptor(m_socketDescriptor);
					if (!bConnected)
					{
						qInfo().noquote() << dtStr << m_socket->errorString() << "Quiting current connection!";

						delete m_socket;
						m_socket = nullptr;

						emit this->sigBadConnection();
						return;
					}
					// 
					m_peerIP = m_socket->peerAddress().toString();
					m_peerPort = m_socket->peerPort();
					// 
					m_localIP = m_socket->localAddress().toString();
					m_localPort = m_socket->localPort();

					qInfo().noquote() << dtStr << "Half Connection! Local Address: " << m_localIP << ":" << m_localPort
						<< ". Peer Address : " << m_peerIP << ":" << m_peerPort;
					m_emConnectionState = EM_HALF_CONNECTION;
					emit this->sigNewConnection();
				}
				else
				{
					m_socket->bind(QHostAddress::AnyIPv4, m_localPort);
				}
			}
			catch (...)
			{

				qInfo().noquote() << dtStr << "Failed to create TCP socket!";
				emit sigBadConnection();
				return;
			}


			connect(m_socket, &QTcpSocket::stateChanged, this, &QTCPConnectionPrivate::onSocketStateChanged);
			connect(m_socket, &QTcpSocket::readyRead, this, &QTCPConnectionPrivate::onReadyRead);

			connect(this, &QTCPConnectionPrivate::connectToHost, m_socket,
				QOverload<const QHostAddress&, quint16, QIODevice::OpenMode>::of(&QTcpSocket::connectToHost));
			connect(this, &QTCPConnectionPrivate::disconnectFromHost, m_socket, &QTcpSocket::disconnectFromHost);

			m_tmConnectionWatcher = new QTimer();
			m_tmConnectionWatcher->setTimerType(Qt::PreciseTimer);
			connect(m_tmConnectionWatcher, &QTimer::timeout, [this]()
				{
					if (++m_badConnectionTime >= m_badConnectionThreshold)
					{
						m_emConnectionState = EM_NO_CONNECTION;
						emit this->sigBadConnection();
					}
				});
			//m_tmConnectionWatcher->start(1000);
		}

		void QTCPConnectionPrivate::startSendTimed(const QByteArray* sendBuffer, int ms)
		{
			if (sendBuffer == nullptr)
			{
				xiffe::messageBoxWarning("发送数据为空! 请确保数据有效!");
				return;
			}
			m_netSendBuffer = const_cast<QByteArray*>(sendBuffer);
			if (m_tmSendTimed)
			{
				m_tmSendTimed->stop();
				m_tmSendTimed->start(ms);
				m_bTimedSending = true;
				return;
			}
			m_tmSendTimed = new QTimer();
			connect(m_tmSendTimed, &QTimer::timeout, this, QOverload<>::of(&QTCPConnectionPrivate::writeRawBytes));
			m_tmSendTimed->setTimerType(Qt::PreciseTimer);
			m_bTimedSending = true;
			m_tmSendTimed->start(ms);
		}

		void QTCPConnectionPrivate::stopSendTimed()
		{
			if (!m_tmSendTimed) return;
			m_bTimedSending = false;
			m_tmSendTimed->stop();
		}

		void QTCPConnectionPrivate::send(const QByteArray* sendBuffer)
		{
			if (m_bTimedSending)
			{
				QString strInfo = QString("发送失败! 请停止周期发送! 本地地址: %1:%2, 远端地址: %3:%4")
					.arg(m_localIP).arg(m_localPort)
					.arg(m_peerIP).arg(m_peerPort);
				xiffe::messageBoxInformation(strInfo);
				return;
			}
			writeRawBytes(sendBuffer);
		}

		void QTCPConnectionPrivate::onSocketStateChanged(QTcpSocket::SocketState connectState)
		{
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			switch (connectState)
			{
			case QAbstractSocket::UnconnectedState:
			{
				qInfo().noquote() << dtStr << "Disconnected! Local Address : " << m_localIP + " : " << m_localPort
					<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;
				m_emConnectionState = EM_NO_CONNECTION;
				emit sigBadConnection();
				break;
			}

			case QAbstractSocket::HostLookupState:
				break;
			case QAbstractSocket::ConnectingState:
			{

				qInfo().noquote() << dtStr << "Connecting!";
				break;
			}
			case QAbstractSocket::ConnectedState:
			{
				// 
				m_peerIP = m_socket->peerAddress().toString();
				m_peerPort = m_socket->peerPort();
				// 
				m_localIP = m_socket->localAddress().toString();
				m_localPort = m_socket->localPort();

				qInfo().noquote() << dtStr << "Half Connection! Local Address : " << m_localIP + " : " << m_localPort
					<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;
				m_emConnectionState = EM_HALF_CONNECTION;
				emit this->sigNewConnection();
				break;
			}

			case QAbstractSocket::BoundState:
				break;
			case QAbstractSocket::ListeningState:
				break;
			case QAbstractSocket::ClosingState:
			{
				// Attempts to close the socket.If there is pending data waiting to be written, 
				// QAbstractSocket will enter ClosingStateand wait until all data has been written.
				// Eventually, it will enter UnconnectedStateand emit the disconnected() signal.
				qInfo().noquote() << dtStr << "Closing connection!  Local Address : " << m_localIP + " : " << m_localPort
					<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;
				break;
			}
			default:
				break;
			}
		}


		void QTCPConnectionPrivate::onReadyRead()
		{
			//qThreadID();
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			qInfo().noquote() << dtStr << "Recv data! Local Address : " << m_localIP + " : " << m_localPort
				<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;
			m_badConnectionTime = 0;

			if (m_emConnectionState == EM_NO_CONNECTION)
			{
				m_socket->readAll();
				return;
			}

			while (true)
			{
				size_t nBytesAvailable = m_socket->bytesAvailable();
				if (nBytesAvailable < NET_MSG_HEADER_SIZE)
				{
					return;
				}
				QByteArray bytes;
				bytes = m_socket->peek(NET_MSG_HEADER_SIZE);
				NetMsgHeader* header = reinterpret_cast<NetMsgHeader*>(bytes.data());
				int nExpectedRecvSize = FromBigEndian<int>(header->MsgSize);

				if (m_socket->bytesAvailable() < nExpectedRecvSize)
				{
					break;
				}

				m_netRecvBuffer = m_socket->read(nExpectedRecvSize);

				if (::strcmp(header->MsgID, NET_MSG_TYPE_HEARTBEAT) == 0)
				{
					// 心跳包!
					break;
				}
				// 
				if (m_netRecvBuffer.back() != '<')
				{
					QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
					QString strInfo = QString("数据接收发生错误! 连接重置! 末尾字符:\'%1\'非法!").arg(m_netRecvBuffer.back());
					qInfo().noquote() << dtStr << strInfo;
					m_emConnectionState = EM_NO_CONNECTION;
					emit this->sigBadConnection();
					break;
				}
				// 客户端首先发送条报文给服务端，服务端正常解析后, 再回复一条报文给客户端;
				// 此操作对客户端和服务端等价!
				if (m_emConnectionState != EM_FULL_CONNECTION)
				{
					m_emConnectionState = EM_FULL_CONNECTION;
					emit this->sigFullConnection();
				}
				socketRecvCallback_(m_netRecvBuffer);
				// 
			}
		}

		bool QTCPConnectionPrivate::writeRawBytes()
		{
			//qThreadID();
			if (m_netSendBuffer == nullptr) return false;
			if (m_emConnectionState == EM_NO_CONNECTION) return false;
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			qInfo().noquote() << dtStr << "Send data! Local Address : " << m_localIP + " : " << m_localPort
				<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;

			char* NetBufferToSend = m_netSendBuffer->data();
			size_t nNeedToWrite = m_netSendBuffer->size();
			int loopCnt = 10;
			do
			{
				qint64  nBytesWriten = m_socket->write(NetBufferToSend, nNeedToWrite);
				if (nBytesWriten == -1)
				{
					QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
					qInfo().noquote() << dtStr << "TCPConnectionPrivate::writeRawBytes() error occured: " << m_socket->errorString()
						<< "Closing connection! Local Address: " << m_localIP + ":" << m_peerIP
						<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;
					m_emConnectionState = EM_NO_CONNECTION;
					emit this->sigBadConnection();
					return false;
				}
				NetBufferToSend += nBytesWriten;
				nNeedToWrite -= nBytesWriten;

			} while (nNeedToWrite != 0 && --loopCnt);

			bool bOk = nNeedToWrite == 0 ? true : false;

			return bOk;
		}

		bool QTCPConnectionPrivate::writeRawBytes(const QByteArray* rawBytesSend)
		{
			//qThreadID();
			if (rawBytesSend == nullptr) return false;
			if (m_emConnectionState == EM_NO_CONNECTION) return false;
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			qInfo().noquote() << dtStr << "Send data! Local Address : " << m_localIP + " : " << m_localPort
				<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;
			const char* NetBufferToSend = rawBytesSend->data();
			size_t nNeedToWrite = rawBytesSend->size();
			int loopCnt = 10;
			do
			{
				qint64  nBytesWriten = m_socket->write(NetBufferToSend, nNeedToWrite);
				if (nBytesWriten == -1)
				{
					QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
					qInfo().noquote() << dtStr << "TCPConnectionPrivate::writeRawBytes() error occured: " << m_socket->errorString()
						<< "Closing connection! Local Address: " << m_localIP + ":" << m_peerIP
						<< ". Peer Address: " << m_peerIP + ":" << m_peerPort;
					m_emConnectionState = EM_NO_CONNECTION;
					emit this->sigBadConnection();
					return false;
				}
				NetBufferToSend += nBytesWriten;
				nNeedToWrite -= nBytesWriten;

			} while (nNeedToWrite != 0 && --loopCnt);

			bool bOk = nNeedToWrite == 0 ? true : false;

			return bOk;
		}

		QTCPConnection::QTCPConnection(qintptr ptrSocketDescriptor,
			const TCPMessageCallback& rawMsgCallback /*= nullptr*/,
			bool bKeepAlive/* = true*/, QObject* parent /*= nullptr*/)
			: m_workThread(nullptr)
			, m_connection(nullptr)
			, TCPMessageCallback_(rawMsgCallback)

		{
			if (!TCPMessageCallback_)
				TCPMessageCallback_ = [](const QTCPConnectionPtr& ptrConnection, const QByteArray& netRecvBuff)
			{

			};
			m_workThread = new QThread;
			m_connection = new QTCPConnectionPrivate(std::bind(&QTCPConnection::onSocketRecv, this, std::placeholders::_1), (qintptr)ptrSocketDescriptor, bKeepAlive);
			m_connection->moveToThread(m_workThread);

			m_workThread->start(QThread::NormalPriority);

			connect(this, &QTCPConnection::start, m_connection, &QTCPConnectionPrivate::run);

			connect(this, &QTCPConnection::connectToHost, m_connection, &QTCPConnectionPrivate::connectToHost);
			connect(this, &QTCPConnection::disconnectFromHost, m_connection, &QTCPConnectionPrivate::disconnectFromHost);

			connect(this, &QTCPConnection::startSendTimed, m_connection, &QTCPConnectionPrivate::startSendTimed);
			connect(this, &QTCPConnection::stopSendTimed, m_connection, &QTCPConnectionPrivate::stopSendTimed);

			connect(this, &QTCPConnection::send, m_connection, &QTCPConnectionPrivate::send);
			connect(this, &QTCPConnection::bsend, m_connection, &QTCPConnectionPrivate::send,
				Qt::BlockingQueuedConnection);

			connect(m_connection, &QTCPConnectionPrivate::sigNewConnection, this, &QTCPConnection::onNewConnectionPrivate);
			connect(m_connection, &QTCPConnectionPrivate::sigBadConnection, this, &QTCPConnection::onBadConnectionPrivate);
			connect(m_connection, &QTCPConnectionPrivate::sigFullConnection, this, &QTCPConnection::onFullConnectionPrivate);

			connect(m_workThread, &QThread::finished, m_connection, &QTCPConnectionPrivate::deleteLater);
			connect(m_workThread, &QThread::finished, m_workThread, &QThread::deleteLater);

		}

		QTCPConnection::QTCPConnection(quint16 clientPort /*= 0*/,
			const TCPMessageCallback& rawMsgCallback /*= nullptr*/,
			bool bKeepAlive/* = true*/, QObject* parent /*= nullptr*/)
			: m_workThread(nullptr)
			, m_connection(nullptr)
			, TCPMessageCallback_(rawMsgCallback)
		{
			if (!TCPMessageCallback_)
				TCPMessageCallback_ = [](const QTCPConnectionPtr& ptrConnection, const QByteArray& netRecvBuff)
			{

			};
			m_workThread = new QThread;
			m_connection = new QTCPConnectionPrivate(std::bind(&QTCPConnection::onSocketRecv, this, std::placeholders::_1), (quint16)clientPort, bKeepAlive);
			m_connection->moveToThread(m_workThread);

			m_workThread->start(QThread::NormalPriority);

			connect(this, &QTCPConnection::start, m_connection, &QTCPConnectionPrivate::run);

			connect(this, &QTCPConnection::connectToHost, m_connection, &QTCPConnectionPrivate::connectToHost);
			connect(this, &QTCPConnection::disconnectFromHost, m_connection, &QTCPConnectionPrivate::disconnectFromHost);

			connect(this, &QTCPConnection::startSendTimed, m_connection, &QTCPConnectionPrivate::startSendTimed);
			connect(this, &QTCPConnection::stopSendTimed, m_connection, &QTCPConnectionPrivate::stopSendTimed);

			connect(this, &QTCPConnection::send, m_connection, &QTCPConnectionPrivate::send);
			connect(this, &QTCPConnection::bsend, m_connection, &QTCPConnectionPrivate::send,
				Qt::BlockingQueuedConnection);
			connect(m_connection, &QTCPConnectionPrivate::sigNewConnection, this, &QTCPConnection::onNewConnectionPrivate);
			connect(m_connection, &QTCPConnectionPrivate::sigBadConnection, this, &QTCPConnection::onBadConnectionPrivate);
			connect(m_connection, &QTCPConnectionPrivate::sigFullConnection, this, &QTCPConnection::onFullConnectionPrivate);

			connect(m_workThread, &QThread::finished, m_connection, &QTCPConnectionPrivate::deleteLater);
			connect(m_workThread, &QThread::finished, m_workThread, &QThread::deleteLater);
		}

		QTCPConnection::~QTCPConnection()
		{
			m_workThread->quit();
			m_workThread->wait();
		}

		QString QTCPConnection::peerAddress()
		{
			return m_connection->m_peerIP;
		}

		quint16 QTCPConnection::peerPort()
		{
			return m_connection->m_peerPort;
		}

		QString QTCPConnection::localAddress()
		{
			return m_connection->m_localIP;
		}

		quint16 QTCPConnection::localPort()
		{
			return m_connection->m_localPort;
		}

		EMConnectionState QTCPConnection::connectionState()
		{
			return m_connection->m_emConnectionState;
		}

		void QTCPConnection::setTCPMessageCallback(const TCPMessageCallback& rawMsgCallback)
		{
			ENSURE_EXPRESSION(rawMsgCallback != nullptr);
			TCPMessageCallback_ = rawMsgCallback;
		}

		void QTCPConnection::setBadConnectionTimeThreshold(int seconds)
		{
			m_connection->m_badConnectionThreshold = seconds;
		}

		const qintptr QTCPConnection::socketDescriptor() const
		{
			return m_connection->m_socketDescriptor;
		}

		void QTCPConnection::onNewConnectionPrivate()
		{
			emit this->sigConnectionStatus(shared_from_this(), m_connection->m_emConnectionState);
		}

		void QTCPConnection::onBadConnectionPrivate()
		{
			emit this->sigConnectionStatus(shared_from_this(), m_connection->m_emConnectionState);
		}

		void QTCPConnection::onFullConnectionPrivate()
		{
			emit this->sigConnectionStatus(shared_from_this(), m_connection->m_emConnectionState);
		}

		void QTCPConnection::onSocketRecv(const QByteArray& netRecvBytes)
		{
			TCPMessageCallback_(shared_from_this(), netRecvBytes);
		}

	} // namespace net
}// namespace xiffe
