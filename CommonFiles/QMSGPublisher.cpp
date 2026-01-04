#include "QMSGPublisher.h"
#include <QDebug>

namespace xiffe {

	QMSGPublisher::QMSGPublisher(const std::string& hostIP /*= "127.0.0.1"*/, int port /*= 6379*/, QObject* parent /*= nullptr*/)
		: QObject(parent)
		, m_thread(nullptr)
		, m_hostIP(hostIP)
		, m_port(port)
		, m_bExit(false)
	{
		qRegisterMetaType<std::string>("std::string");
		connectToService();
		m_thread = new QThread(this);
		moveToThread(m_thread);
		m_thread->start();
	}

	QMSGPublisher::~QMSGPublisher()
	{
		m_bExit = true;

		std::lock_guard<std::mutex> lok(m_mxExit);

		if (m_thread->isRunning()) {
			m_thread->quit();
			m_thread->wait();
		}
	}

	void QMSGPublisher::publish(const std::string& channel, const std::string& data)
	{
		QMetaObject::invokeMethod(this, "_publish", Qt::QueuedConnection,
			Q_ARG(std::string, channel), Q_ARG(std::string, data));
	}

	void QMSGPublisher::connectToService()
	{
		ConnectionOptions conn_options;
		conn_options.host = m_hostIP;  // Required.
		conn_options.port = m_port; // Optional. The default port is 6379.
		// Optional. Timeout before we successfully send request to or receive response from redis.
		// By default, the timeout is 0ms, i.e. never timeout and block until we send or receive successfuly.
		// NOTE: if any command is timed out, we throw a TimeoutError exception.
		conn_options.socket_timeout = std::chrono::milliseconds(0);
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

	void QMSGPublisher::_publish(const std::string& channel, const std::string& data)
	{
		try {
			m_redis->publish(channel, data);
		}
		catch (const sw::redis::Error& e) {
			// 按文档的说法, 执行命令出错会抛出异常
			// 即便异常, 继续执行命令底层会尝试重连
			qDebug() << "Error publishing message:" << QString::fromStdString(e.what());
			std::thread([this, channel, data]()
				{
					bool bOk = false;
					std::chrono::milliseconds ms(3000);
					std::lock_guard<std::mutex> lok(m_mxExit);
					int i = 1;
					for (; i <= 10; ++i) {
						qDebug() << "Retry publishing message, " << i << "...";
						try {
							m_redis->publish(channel, data);
							bOk = true;
							break;
						}
						catch (const sw::redis::Error& e) {
							// 如何优雅退出.
							if (m_bExit) break;
							std::this_thread::sleep_for(ms);
						}
					}
					if (!bOk) {
						qDebug() << "Failed to republish the message after trying " << i << " attempting.";
					}
				}
			).detach();
		}
	}
}
