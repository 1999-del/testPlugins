#include "QMSGSubscriber.h"
#include <QDebug>
namespace xiffe {


	QMSGSubscriber::QMSGSubscriber(const std::string& hostIP /*= "127.0.0.1"*/, int port /*= 6379*/,
		QObject* parent /*= nullptr*/)
		: QObject(parent)
		, m_redis(nullptr)
		, m_suber(nullptr)
		, m_bExit(false)
		, m_hostIP(hostIP)
		, m_port(port)
	{
		qRegisterMetaType<std::string>("std::string");
		qRegisterMetaType<std::wstring>("std::wstring");
		qRegisterMetaType<std::vector<std::string>>("std::vector<std::string>");

		connectToService();
		m_thread = new QThread(this);
		moveToThread(m_thread);
		m_thread->start();
	}

	QMSGSubscriber::~QMSGSubscriber()
	{
		m_bExit = true;
		std::lock_guard<std::mutex> lok(m_mxExit);

		if (m_suber.get()) {
			m_suber->unsubscribe();
		}

		if (m_thread->isRunning()) {
			m_thread->quit();
			m_thread->wait();
		}
	}

	void QMSGSubscriber::subscribe(const std::vector<std::string>& channels, MsgCallback msg_callback)
	{
		msg_callback_ = msg_callback;
		QMetaObject::invokeMethod(this, "_subscribe", Qt::QueuedConnection, Q_ARG(const std::vector<std::string>&, channels));
	}


	void QMSGSubscriber::connectToService()
	{
		ConnectionOptions conn_options;
		conn_options.host = m_hostIP;  // Required.
		conn_options.port = m_port; // Optional. The default port is 6379.
		// Optional. Timeout before we successfully send request to or receive response from redis.
		// By default, the timeout is 0ms, i.e. never timeout and block until we send or receive successfuly.
		// NOTE: if any command is timed out, we throw a TimeoutError exception.
		conn_options.socket_timeout = std::chrono::milliseconds(3000);
		conn_options.keep_alive = true;
		// 
		ConnectionPoolOptions pool_options;
		pool_options.size = 5;  // Pool size, i.e. max number of connections.
		// Optional. Max time to wait for a connection. 0ms by default, which means wait forever.
		// Say, the pool size is 3, while 4 threds try to fetch the connection, one of them will be blocked.
		pool_options.wait_timeout = std::chrono::milliseconds(0);
		// Optional. Max lifetime of a connection. 0ms by default, which means never expire the connection.
		// If the connection has been created for a long time, i.e. more than `connection_lifetime`,
		// it will be expired and reconnected.
		pool_options.connection_lifetime = std::chrono::minutes(0);
		// 并非真的建立连接. 只是分配了连接池.
		m_redis = std::make_shared<Redis>(conn_options, pool_options);
	}

	void QMSGSubscriber::_subscribe(const std::vector<std::string>& channels)
	{
		if (m_bExit) return;

		QString subchannels;
		for (int i = 0; i < channels.size(); ++i) {
			subchannels.append(channels[i].c_str());
			subchannels.append("; ");
		}
		int dx = subchannels.lastIndexOf(";");
		subchannels = subchannels.mid(0, dx);

		try {
			m_suber = std::make_shared<Subscriber>(m_redis->subscriber());
			// std::function<void(std::string channel, std::string msg)>
			for (auto channel : channels) {
				m_suber->subscribe(channel);
			}
			QString strMsg = QString("Subscribe channel \"%1\" successfully!")
				.arg(subchannels);

			emit this->sigSubscribeStatus(subchannels.toStdString(), strMsg.toStdWString(), true);

			m_suber->on_message([this](const std::string& channel, const std::string& msg)
				{
					msg_callback_(channel, msg);
				});

			std::thread([this, channels, subchannels]()
				{
					std::lock_guard<std::mutex> lok(m_mxExit);

					for (;;)
					{
						if (m_bExit) break;

						try {
							m_suber->consume();
							qDebug() << "One Message Consumed...";
						}
						catch (const TimeoutError& err)
						{
							continue;
						}
						catch (const sw::redis::Error& err)
						{
							QString strMsg = QString("Error occurred when consuming messages of channel \"%1\". Error: % 2. Trying to resubscribe...")
								.arg(subchannels)
								.arg(QString::fromStdString(err.what()));
							emit this->sigSubscribeStatus(subchannels.toStdString(), strMsg.toStdWString(), false);
							QMetaObject::invokeMethod(this, "_subscribe", Qt::QueuedConnection, Q_ARG(const std::vector<std::string>&, channels));
							break;
						}
					}
				}
			).detach();
		}
		catch (const Error& err)
		{
			QString strMsg = QString("Subscribe channel \"%1\" error occurred. Error: %2. Trying to resubscribe...")
				.arg(subchannels)
				.arg(QString::fromStdString(err.what()));

			emit this->sigSubscribeStatus(subchannels.toStdString(), strMsg.toStdWString(), false);

			QMetaObject::invokeMethod(this, "_subscribe", Qt::QueuedConnection, Q_ARG(const std::vector<std::string>&, channels));
		}
	}
}