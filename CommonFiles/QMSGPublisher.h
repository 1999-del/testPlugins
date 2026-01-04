#pragma once
/****************************************************************************
 * @file    : QMSGPublisher.h
 * @version : 1.0.0
 * @author  : Xi Yuyang
 * @date    : 2024-12-07
 * @brief   : 消息的订阅发布::发布.利用Redis实现.
 *
 *            Lazily Create Connection
			  Connections in the pool are lazily created. When the connection pool is
			  initialized, i.e. the constructor of Redis, Redis does NOT connect to
			  the server. Instead, it connects to the server only when you try to send
			  command. In this way, we can avoid unnecessary connections. So if the
			  pool size is 5, but the number of max concurrent connections is 3, there
			  will be only 3 connections in the pool.

			  Connection Failure
			  You don't need to check whether Redis object connects to server successfully.
			  If Redis fails to create a connection to Redis server, or the connection is
			  broken at some time, it throws an exception of type Error when you try to send
			  command with Redis. Even when you get an exception, i.e. the connection is
			  broken, you don't need to create a new Redis object. You can reuse the Redis
			  object to send commands, and the Redis object will try to reconnect to server
			  automatically. If it reconnects successfully, it sends command to server.
			  Otherwise, it throws an exception again.
			  See the Exception section for details on exceptions.

			  Reuse Redis object As Much As Possible
			  It's NOT cheap to create a Redis object, since it will create new connections to
			  Redis server. So you'd better reuse Redis object as much as possible. Also, it's
			  safe to call Redis' member functions in multi-thread environment, and you can share
			  Redis object in multiple threads.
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
#include <QThread>
#include "lib_redis.h"

namespace xiffe {

	DECLARE_SW_REDIS

	class QMSGPublisher : public QObject
	{
		Q_OBJECT
	public:
		QMSGPublisher(const std::string& hostIP = "127.0.0.1", int port = 6379, QObject* parent = nullptr);
		~QMSGPublisher();
		// 对外提供的发布消息的接口，在主线程调用此方法，通过信号槽机制在子线程执行发布操作
		void publish(const std::string& channel, const std::string& data);
	private slots:
		// 在子线程中执行发布消息的操
		void _publish(const std::string& channel, const std::string& data);
		void connectToService();
	private:
		std::string m_hostIP;
		int m_port;
		std::shared_ptr<Redis> m_redis;
		QThread* m_thread;
		std::mutex m_mxExit;
		bool m_bExit;
	};
}
