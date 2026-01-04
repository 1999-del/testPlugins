#pragma once
/****************************************************************************
 * @file    : QMSGSubscriber.h
 * @version : 1.0.0
 * @author  : Xi Yuyang
 * @date    : 2024-12-07
 * @brief   : 消息的订阅发布::订阅.利用Redis实现.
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
#include <QTimer>
#include "lib_redis.h"

typedef void(*MsgCallback)(const std::string&, const std::string&);

namespace xiffe {

	DECLARE_SW_REDIS

	class QMSGSubscriber : public QObject
	{
		Q_OBJECT
	public:
		QMSGSubscriber(const std::string& hostIP = "127.0.0.1", int port = 6379, QObject* parent = nullptr);
		~QMSGSubscriber();

		// 订阅指定频道，在主线程调用此方法
		void subscribe(const std::vector<std::string>& channels, MsgCallback msg_callback);
	signals:
		void sigSubscribeStatus(std::string channel, std::wstring subscriber_msg, bool bSucess);

	private slots:
		// 在子线程中执行订阅频道的操作，添加重连逻辑以应对订阅过程中连接断开的情况，并受取消重连标志位控制，使用Protobuf进行反序列化
		void _subscribe(const std::vector<std::string>& channels);
		void connectToService();
	private:
		std::string m_hostIP;
		int m_port;

		std::shared_ptr<Redis> m_redis;
		std::shared_ptr<Subscriber> m_suber;
		MsgCallback msg_callback_;
		QThread* m_thread;
		bool m_bExit;
		std::mutex m_mxExit;
	};
}
