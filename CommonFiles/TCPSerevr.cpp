#include "TCPSerevr.h"
#include <QtEndian>
#include "QProfile.h"
QByteArray ssss;
namespace xiffe {
	namespace net {
		TCPSerevr::TCPSerevr(QString strServerName, WriteWarningFunc pWarningFunc/* = nullptr*/, void* pContext /*= nullptr*/,
			QObject* parent /*= nullptr*/)
			: QTcpServer(parent)
			, m_serverName(strServerName)
			, m_bOpened(false)
			, m_serverPort(0)
			, writeWarning(pWarningFunc)
			, m_pContext(pContext)
			, m_nMaxConnection(10)
			, diapatcher_(std::bind(&TCPSerevr::onUnknownMessage, this, _1, _2, _3))
			, codec_(std::bind(&QProtobufDispatcher::onProtobufMessage, &diapatcher_, _1, _2, _3))
		{
			setMessageCallback(std::bind(&QProtobufCodec::onMessage, &codec_, _1, _2));

			QNetworkProxyFactory::setUseSystemConfiguration(false);

			setMaxPendingConnections(m_nMaxConnection);
			m_Connections.clear();
			if (writeWarning == nullptr)
			{
				writeWarning = [](const long, const std::wstring&, void*) {};
			}
		}

		TCPSerevr::~TCPSerevr()
		{

		}

		void TCPSerevr::setMaxConnections(int numConnections)
		{
			m_nMaxConnection = numConnections;
			setMaxPendingConnections(m_nMaxConnection);
		}

		int TCPSerevr::maxConnections()
		{
			return m_nMaxConnection;
		}

		void TCPSerevr::setWarningFunc(const WriteWarningFunc pWarningFunc, void* pContext)
		{
			ENSURE_EXPRESSION(pWarningFunc);
			m_pContext = pContext;
			writeWarning = pWarningFunc;
		}

		bool TCPSerevr::openServer(quint16 listenPort /*= 0*/, const QHostAddress& address /*= QHostAddress::Any*/)
		{
			m_serverIP = address.toString();
			//m_serverIP = "192.168.50.171";
			m_serverPort = listenPort;
			m_bOpened = listen(address, listenPort);
			if (!m_bOpened)
			{
				std::wstringstream errInfo;
				errInfo << L"[TCPSerevr] Listening error: " << errorString().toStdWString();
				qInfo().noquote() << errInfo.str();
				writeWarning(MSG_USER_ERROR, errInfo.str(), m_pContext);
			}
			emit sigOpenStatus(m_serverIP, m_serverPort, m_bOpened);
			return m_bOpened;
		}

		void TCPSerevr::closeServer()
		{
			closeClientConnections();
			close();
		}

		void TCPSerevr::kickoff(QTCPConnectionPtr ptrTCPConnection)
		{
			this->sigBadConnection(ptrTCPConnection);

			for (auto it = m_Connections.begin(); it != m_Connections.end();)
			{
				if (*it == ptrTCPConnection)
				{
					it = m_Connections.erase(it);
					break;
				}
				it++;
			}
		}

		void TCPSerevr::closeClientConnections()
		{
			if (!m_Connections.size()) return;
			m_Connections.clear();
		}

		void TCPSerevr::onConnectionStatus(QTCPConnectionPtr ptrTCPConnection, EMConnectionState connState)
		{
			switch (connState)
			{
			case xiffe::net::EM_NO_CONNECTION:
			{
				kickoff(ptrTCPConnection);
				break;
			}
			case xiffe::net::EM_HALF_CONNECTION:
			{
				this->sigNewConnection(ptrTCPConnection);
				break;
			}
			case xiffe::net::EM_FULL_CONNECTION:
			{
				this->sigFullConnection(ptrTCPConnection);
				break;
			}
			}
		}

		bool TCPSerevr::isOpend()
		{
			return m_bOpened;
		}

		QString TCPSerevr::serverName()
		{
			return m_serverName;
		}

		void TCPSerevr::setMessageCallback(const TCPMessageCallback& messageCall)
		{
			ENSURE_EXPRESSION(messageCall != nullptr);
			messageCall_ = messageCall;
		}

		void TCPSerevr::onUnknownMessage(const QTCPConnectionPtr& ptrTCPConnection, const GMessagePtr& message, const QByteArray& rawBuffer)
		{
			qInfo().noquote() << "[TCPSerevr] Unknown Message! Make sure The Message Registered! "
				<< "Local Address: " << ptrTCPConnection->localAddress() << ":" << ptrTCPConnection->localPort()
				<< ", Peer Address: " << ptrTCPConnection->peerAddress() << ":" << ptrTCPConnection->peerPort();
		}

		void TCPSerevr::incomingConnection(qintptr ptrSocketDescriptor)
		{
			// 此函数能被调用说明连接队列尚未超过最大允许连接数, 且socket是合法的。
			// The socketDescriptor argument is the native socket descriptor for the accepted connection.
			// 连接已经建立了! 
			std::shared_ptr<QTCPConnection> ptrTCPConnection = std::make_shared<QTCPConnection>(ptrSocketDescriptor, messageCall_);
			connect(ptrTCPConnection.get(), &QTCPConnection::sigConnectionStatus, this, &TCPSerevr::onConnectionStatus);
			m_Connections.insert(ptrSocketDescriptor, ptrTCPConnection);
			ptrTCPConnection->start();
		}
	}
}
