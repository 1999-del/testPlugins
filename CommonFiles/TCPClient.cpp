#include "TCPClient.h"

namespace xiffe
{
	namespace net
	{
		TCPClient::TCPClient(QString strClientName, WriteWarningFunc pWarningFunc /*= nullptr*/,
			void* pContext /*= nullptr*/, QObject* parent /*= nullptr*/)
			: m_pContext(pContext)
			, m_ptrConnection(nullptr)
			, m_bConnected(false)
			, m_bNeedReconn(false)
			, m_clientPort(0)
			, m_strClientName(strClientName)
			, writeWarning(pWarningFunc)
			, diapatcher_(std::bind(&TCPClient::onUnknownMessage, this, _1, _2, _3))
			, codec_(std::bind(&QProtobufDispatcher::onProtobufMessage, &diapatcher_, _1, _2, _3))
			, QObject(parent)
		{
			setMessageCallback(std::bind(&QProtobufCodec::onMessage, &codec_, _1, _2));
			QNetworkProxyFactory::setUseSystemConfiguration(false);
			if (writeWarning == nullptr)
			{
				writeWarning = [](const long, const std::wstring&, void*) {};
			}

			m_tmTryReconn = new QTimer(this);
			connect(m_tmTryReconn, &QTimer::timeout, this, &TCPClient::tryReconn);
		}

		TCPClient::~TCPClient()
		{
			m_tmTryReconn->stop();
			m_bNeedReconn = false;

			if (m_ptrConnection.get())
			{
				m_ptrConnection->disconnectFromHost();
			}
		}

		void TCPClient::bind(quint16 port /*= 0*/)
		{
			m_clientPort = port;
		}

		void TCPClient::connectToHost(quint16 serverPort, QString serverIP)
		{
			if (m_bConnected) return;
			// 
			m_ptrConnection = std::make_shared<xiffe::net::QTCPConnection>(m_clientPort, messageCall_);

			connect(m_ptrConnection.get(), &QTCPConnection::sigConnectionStatus, this, &TCPClient::onConnectionStatus);
			m_ptrConnection->start();

			m_serverIP = serverIP;
			m_serverPort = serverPort;
			m_bNeedReconn = false;

			m_ptrConnection->connectToHost(QHostAddress(m_serverIP), m_serverPort);

			setReConnectionTimeout();

			if (!m_tmTryReconn->isActive())
			{
				m_tmTryReconn->start(1000);
			}

		}

		void TCPClient::disConnectFromHost()
		{
			// 如果服务端主动关闭连接, 可能导致m_tempSocket的State永远处于Co
			m_ptrConnection.reset();
			m_bConnected = false;
			m_bNeedReconn = !m_bConnected;
		}

		bool TCPClient::send(const QByteArray* rawByteArray)
		{
			if (!m_bConnected)
			{
				return false;
			}
			m_ptrConnection->send(rawByteArray);
			return true;
		}

		bool TCPClient::send_and_wait(const QByteArray* rawByteArray)
		{
			if (!m_bConnected)
			{
				return false;
			}
			m_ptrConnection->bsend(rawByteArray);
			return true;
		}

		void TCPClient::onUnknownMessage(const QTCPConnectionPtr& ptrTCPConnection, const GMessagePtr& message, const QByteArray& rawBuffer)
		{
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			qInfo().noquote() << dtStr << "[TCPClient] Unknown Message! Make sure The Message Registered! "
				<< "Local Address: " << ptrTCPConnection->localAddress() << ":" << ptrTCPConnection->localPort()
				<< ", Peer Address: " << ptrTCPConnection->peerAddress() << ":" << ptrTCPConnection->peerPort();
		}

		void TCPClient::setMessageCallback(const TCPMessageCallback& messageCall)
		{
			ENSURE_EXPRESSION(messageCall != nullptr);
			messageCall_ = messageCall;
		}

		void TCPClient::setWarningFunc(const WriteWarningFunc pWarningFunc, void* pContext)
		{
			ENSURE_EXPRESSION(pWarningFunc != nullptr);
			writeWarning = pWarningFunc;
		}

		QString TCPClient::clientName()
		{
			return m_strClientName;
		}

		void TCPClient::onConnectionStatus(QTCPConnectionPtr ptrTCPConnection, EMConnectionState connState)
		{
			QString dtStr = QDateTime::currentDateTime().toString("MM-dd hh:mm:ss.zzz ");
			switch (connState)
			{
			case xiffe::net::EM_NO_CONNECTION:
			{
				qInfo().noquote() << "------------------------------------------------------";
				qInfo().noquote() << "TCPClient::onConnectionStatus: " << "EM_NO_CONNECTION";
				qInfo().noquote() << "------------------------------------------------------";
				emit this->sigBadConnection(ptrTCPConnection);

				disConnectFromHost();

				break;
			}
			case xiffe::net::EM_HALF_CONNECTION:
			{
				m_bConnected = true;
				m_bNeedReconn = !m_bConnected;
				qInfo().noquote() << dtStr << "TCPClient::onConnectionStatus: xiffe::net::EM_HALF_CONNECTION";
				emit this->sigNewConnection(ptrTCPConnection);
				break;
			}

			case xiffe::net::EM_FULL_CONNECTION:
			{
				emit this->sigFullConnection(ptrTCPConnection);
				break;
			}
			}
		}

		void TCPClient::tryReconn()
		{
			if (!m_bNeedReconn) return;
			m_bNeedReconn = false;
			m_ptrConnection = std::make_shared<xiffe::net::QTCPConnection>(m_clientPort, messageCall_);
			connect(m_ptrConnection.get(), &QTCPConnection::sigConnectionStatus, this, &TCPClient::onConnectionStatus);
			m_ptrConnection->start();

			m_ptrConnection->connectToHost(QHostAddress(m_serverIP), m_serverPort);

			setReConnectionTimeout();
		}

		void TCPClient::setReConnectionTimeout(int ms /*= 10000*/)
		{
			QTimer::singleShot(ms, [this]() {
				if (m_bConnected) return;
				m_bNeedReconn = true;
				});
		}

	}
}
