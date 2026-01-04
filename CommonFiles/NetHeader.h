#pragma once
/****************************************************************************
 * @file    : NetHeader.h
 * @version : 1.0.0
 * @author  : Xi Yuyang
 * @date    : 2023-08-14
 * @brief   : 所有网络相关数据在此定义;
 *            TCP/IP 协议四层模型：    链路层、      网络层、     传输层、     应用层
 *                                        |             |            |
 *                                        |             |            |
 *            对应的数据关系：   以太网的数据帧{      IP包       {TCP/UDP      {DATA}}}
 *            应用层的数据包最大建议不超过1472字节；
 *            太大，链路层就会拆包,导致半包问题;
 *            应用层的数据不要太小, 太小，底层认为不值得发送，就会把多个包一起发送出去, 出现粘包;
 *            如何解决？
 *            粘包问题设计数据包结束符解决; 半包问题通过指定包大小解决。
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

 /*******************************************************************************/
 /*******************************************************************************/
#include <iostream>
#include <memory>
#include <mutex>
#include <sstream>
#include <iomanip>
#include <assert.h>
#include <QtEndian>
#include "XCommon.h"
#include <lib_xiffe.h>

#define CHAR_LEN_PLATE_ID  20
#define CHAR_LEN_ERR_TXT   128
// 
// 标准协议结束符
#define NET_MSG_TERMINATOR_CHAR ((char)0x0A)
// 非标准char[2] = {'!', '<'}; 
// ASCII 码: PLC不方便写传输功能码？扯JBD!
// 字符        十进制        十六进制
// '!'           33            0x21
// '<'           60            0x3C
// https://www.ad.siemens.com.cn/productportal/prods/s7-1200_plc_easy_plus/07-Program/02-basic/01-Data_Type/09-String.html 
// 换行符: '$LText' 或 '$0AText'
// 
// 一些特殊字符，控制符(或称功能码)
// 换行符        10            0x0A
// STX            2            0x02
// ETX            3            0x03
// 
#define NET_MSG_TERMINATOR ((short)0x213C)
// 
#define NET_MSG_TERMINATOR_LOW    XLOBYTE(NET_MSG_TERMINATOR)
#define NET_MSG_TERMINATOR_HIGH   XHIBYTE(NET_MSG_TERMINATOR)
// 
// 

template<typename T>
T xToBigEndian(T src)
{
	return src;
}

template<typename T>
T xFromBigEndian(T src)
{
	return src;
}

template<typename T>
T xToLittleEndian(T src)
{
	return src;
}

template<typename T>
T xFromLittleEndian(T src)
{
	return src;
}


#if 0
#define ToBigEndian      xToBigEndian 
#define FromBigEndian	  xFromBigEndian
#define ToLittleEndian   xToLittleEndian 
#define FromLittleEndian xFromLittleEndian 
#else
#define ToBigEndian  qToBigEndian
#define FromBigEndian  qFromBigEndian
#define ToLittleEndian qToLittleEndian
#define FromLittleEndian qFromLittleEndian
#endif // TEST_NET_SEDNRECV

// 网络收发
// push指令将当前对齐方式入栈, 并设置新的对齐方式为1字节;

// 为了避免大小端转换, 全部以字节标识!
// 
// 数字, 整形分为 char, char[2], char[4], char[8], 内容位数不足以填充字段则左补零; 
// 例  如: int = 421, 转成字符串"421", 存入char[4], 则左补零==>"0421"
// 字符串: 右补零;
// 
namespace xiffe {
	class ConvertHelper {
	public:
		// 必须是整型, 否则断言！位数不足则左补零;
		template <typename N>
		static inline void IntToCharArray(N nSrc, std::string& destArray, const int fixedStrLen = 4)
		{
			static_assert(std::is_integral<N>::value, "Integral required.");
			std::stringstream ss;
			if (nSrc >= 0)
				ss.setf(std::ios_base::right, std::ios_base::adjustfield) <<
				ss.setf(std::ios_base::dec, std::ios_base::basefield);
			else
				ss.setf(std::ios_base::internal, std::ios_base::adjustfield) <<
				ss.setf(std::ios_base::dec, std::ios_base::basefield);
			ss << std::setfill('0') << std::setw(fixedStrLen) << nSrc;

			destArray = std::string(ss.str());
		}
		template <typename N>
		static inline void IntToCharArray(N nSrc, char* destArray, const int destLen, const int fixedStrLen = 4)
		{
			static_assert(std::is_integral<N>::value, "Integral required.");
			assert(destArray != nullptr);
			assert(destLen == fixedStrLen);
			std::stringstream ss;

			if (nSrc >= 0)
				ss.setf(std::ios_base::right, std::ios_base::adjustfield) <<
				ss.setf(std::ios_base::dec, std::ios_base::basefield);
			else
				ss.setf(std::ios_base::internal, std::ios_base::adjustfield) <<
				ss.setf(std::ios_base::dec, std::ios_base::basefield);
			ss << std::setfill('0') << std::setw(fixedStrLen) << nSrc;

			memcpy(destArray, ss.str().c_str(), fixedStrLen);
		}
		// 必须是浮点, 否则断言！位数不足则左补零;
		// precision 控制小数位数
		// fixedLen 控制字符串整体长度
		template <typename F>
		static inline void FloatToCharArray(F fSrc, std::string& destArray, const int fixedStrLen = 8, const int precision = 2)
		{
			static_assert(std::is_floating_point<F>::value, "Floating point required.");
			std::stringstream ss;
			ss.setf(std::ios_base::right, std::ios_base::adjustfield) <<
				ss.setf(std::ios_base::dec, std::ios_base::basefield) <<
				ss.setf(std::ios_base::fixed, std::ios_base::floatfield) <<
				ss.setf(ss.showpoint);
			ss << std::setfill('0') << std::setw(fixedStrLen) << std::setprecision(precision) << fSrc;
			destArray = std::string(ss.str());
		}
		template <typename F>
		static inline void FloatToCharArray(F fSrc, char* destArray, const int destLen, const int fixedStrLen = 8, const int precision = 1)
		{
			static_assert(std::is_floating_point<F>::value, "Floating point required.");
			assert(destArray != nullptr);
			assert(destLen == fixedStrLen);
			std::stringstream ss;
			ss.setf(std::ios_base::right, std::ios_base::adjustfield) <<
				ss.setf(std::ios_base::dec, std::ios_base::basefield) <<
				ss.setf(std::ios_base::fixed, std::ios_base::floatfield) <<
				ss.setf(ss.showpoint);
			ss << std::setfill('0') << std::setw(fixedStrLen) << std::setprecision(precision) << fSrc;
			memcpy(destArray, ss.str().c_str(), fixedStrLen);
		}
		// 
		template <typename N>
		static inline N CharArrayToNumerical(const std::string& srcArray)
		{
			N nVal = 0;
			std::stringstream ss;
			ss << srcArray;
			ss >> nVal;
			return nVal;
		}
		// 字符右补'\0'
		static inline void PaddingCharArray(char* destArray, const int destLen, const std::string& srcStr)
		{
			assert(destArray != nullptr);
			assert(destLen >= srcStr.size());
			memset(destArray, 0, destLen);
			memcpy(destArray, srcStr.c_str(), srcStr.size());
		}
		static inline void PaddingCharArray(char* destArray, const int destLen, const char* srcArray, const int srcLen)
		{
			assert(destArray != nullptr);
			assert(srcArray != nullptr);
			assert(destLen >= srcLen);
			memset(destArray, 0, destLen);
			memcpy(destArray, srcArray, srcLen);
		}
		// 
	private:
		ConvertHelper() = delete;
		~ConvertHelper() = delete;
	};
}

#pragma pack(push, 1)
// 
#define NET_MSG_HEADER_SIZE  sizeof(NetMsgHeader)
#define NET_MSG_TERMINATOR_SIZE sizeof(NET_MSG_TERMINATOR)
// 含字符串结束符'\0', 18个!
// MsgID 最多包含31位有效字符, 结束符占1位!
// sizeof("2")返回2(含结束符)
#define NET_MSG_TYPE_UNKNOWN       "xiffe.net.unknown"
#define NET_MSG_TYPE_HEARTBEAT     "xiffe.net.heartbeat"
#define NET_MSG_TYPE_PNSYNCToLV3   "xiffe.net.OCRSlabAskPN"
#define NET_MSG_TYPE_LV3SYNCToPN   "xiffe.net.OCRSlabAnsPN"
// 

// 如果涉及到PLC通信, PLC字符串可用String类型 
// 西门子PLC字符串最大长度256个字符, 实际最大有效长度254; 头部两个字节保留, 
// 分别标识总长度和有效长度！

// PLC数据类型: 
// 
// Char          1 Byte
// Int           2 Bytes
// DInt          4 Bytes
// Real          4 Bytes
// String[256]   256 Bytes // 总长256个字符, 0 填充256, 1填充有效长度！

inline std::string FromPLCString(const char* PLCString)
{
	assert(PLCString != nullptr);
	int totalLen = PLCString[0];
	int dataLen = PLCString[1];
	assert(totalLen >= (dataLen + 2));
	// PLC最多支持到256个字符, 此处257个字符目的是保证末尾字符为'\0';
	char pcstr[257] = { 0 };
	memcpy(pcstr, &PLCString[2], dataLen);
	return std::string(pcstr);

}
// PLCString 预先已分配内存PLCString[totalLen]
inline void ToPLCString(char* PLCString, int totalLen, const std::string& PCString)
{
	assert(PLCString != nullptr && totalLen <= 256);
	assert(PCString.length() <= totalLen);
	int dataLen = PCString.length();
	PLCString[0] = totalLen;
	PLCString[1] = dataLen;
	memcpy(PLCString + 2, PCString.c_str(), dataLen);
}

struct NetMsgHeader
{
	// 整形, 整个报文字节长度，包含结束符(0x0a)
	int MsgSize;
	// 字符串, 本报文消息全名!
	// 形式：xiffe.net.CKRequest, 末尾含'\0'; 有效长度为31;

	char MsgID[32];
	// 消息发送日期, 格式："yyyyMMdd"
	char MsgDate[8];
	// 消息发送时间, 精确到ms,格式:"hhmmsszzz"
	char MsgTime[10];
	// 发送端主机描述符，2个字符, 如"S1"
	char SendHost[2];
	// 接收端主机描述符, 2个字符, 如"R1"
	char RecvHost[2];
	// 传送功能码:'D':发送数据;'S':"发送成功";'B':发送出错
	char TXCode[2];
	// 
	static size_t NetMsgHeaderSize()
	{
		return NET_MSG_HEADER_SIZE;
	}

	NetMsgHeader()
		: SendHost{ 'C','K' }
		, RecvHost{ '0', '0' }
		, TXCode{ 'D','\0' }
		, MsgSize(sizeof(NetMsgHeader) + 2)
	{
		xiffe::ConvertHelper::PaddingCharArray(MsgID, sizeof(MsgID), NET_MSG_TYPE_UNKNOWN, ::strlen(NET_MSG_TYPE_UNKNOWN));
		setCurrentDateTime();
	}

	void setCurrentDateTime()
	{
		std::string strTime = xiffe::formatCurrentDateTime("yyyyMMddhhmmsszzz");
		const char* chDate = strTime.c_str();
		const char* chTime = chDate + sizeof(MsgDate);
		// 
		memcpy(MsgDate, chDate, sizeof(MsgDate));
		memcpy(MsgTime, chTime, sizeof(MsgTime));
	}
	//
	NetMsgHeader(const NetMsgHeader& rth)
	{
		memcpy(this, &rth, sizeof(NetMsgHeader));
	}
	// 
	NetMsgHeader& operator=(const NetMsgHeader& rth)
	{
		if (this != &rth)
		{
			memcpy(this, &rth, sizeof(NetMsgHeader));
		}
		return *this;
	}

	static inline void HostToNet(const NetMsgHeader& HostDataHeader, NetMsgHeader& NetDataHeader)
	{
		memcpy(&NetDataHeader, &HostDataHeader, sizeof(NetMsgHeader));
		NetDataHeader.MsgSize = ToBigEndian<int>(HostDataHeader.MsgSize);
	}

	static inline void NetToHost(const NetMsgHeader& NetDataHeader, NetMsgHeader& HostDataHeader)
	{
		memcpy(&HostDataHeader, &NetDataHeader, sizeof(NetMsgHeader));
		HostDataHeader.MsgSize = FromBigEndian<int>(NetDataHeader.MsgSize);
	}

};
//
struct NetMsgEnder
{
	NetMsgEnder()
	{
		this->terminator[0] = '!';
		this->terminator[1] = '<';
	}

	NetMsgEnder(const NetMsgEnder& rth)
	{
		memcpy(terminator, rth.terminator, sizeof(terminator));
	}
	NetMsgEnder& operator=(const NetMsgEnder& rth)
	{
		if (this != &rth)
		{
			memcpy(terminator, rth.terminator, sizeof(terminator));
		}
		return *this;
	}
	char terminator[2];
};

struct NetHeartBeat
{
	NetHeartBeat()
	{
		memset(Header.MsgID, 0, sizeof(Header.MsgID));
		memcpy(Header.MsgID, NET_MSG_TYPE_HEARTBEAT, ::strlen(NET_MSG_TYPE_HEARTBEAT));
	}
	NetMsgHeader Header;
	NetMsgEnder Terminator;
};

struct NetMsgPNRSyncFromLV3
{
	// 
	short PulseSyncPN;
	short PlateIDNum;
	short RecoPosID;
	short AskShoot;
	char  PlateID[10][CHAR_LEN_PLATE_ID];
	// 
	NetMsgPNRSyncFromLV3()
	{
		memset(this, 0, sizeof(NetMsgPNRSyncFromLV3));
	}
	// 
	NetMsgPNRSyncFromLV3(const NetMsgPNRSyncFromLV3& rth)
	{
		memcpy(this, &rth, sizeof(NetMsgPNRSyncFromLV3));
	}
	// 
	NetMsgPNRSyncFromLV3& operator=(const NetMsgPNRSyncFromLV3& rth)
	{
		if (this != &rth)
		{
			memcpy(this, &rth, sizeof(NetMsgPNRSyncFromLV3));
		}
		return *this;
	}
};

struct NetMsgPNRSyncToLV3
{
	// 
	short PulseSyncPN;
	short PlateIDNum;
	short RecoPosID;
	short sSparse1;
	char  PlateID[10][CHAR_LEN_PLATE_ID];

	NetMsgPNRSyncToLV3()
	{
		memset(this, 0, sizeof(NetMsgPNRSyncToLV3));
	}
	// 
	NetMsgPNRSyncToLV3(const NetMsgPNRSyncToLV3& rth)
	{
		memcpy(this, &rth, sizeof(NetMsgPNRSyncToLV3));
	}
	// 
	NetMsgPNRSyncToLV3& operator=(const NetMsgPNRSyncToLV3& rth)
	{
		if (this != &rth)
		{
			memcpy(this, &rth, sizeof(NetMsgPNRSyncToLV3));
		}
		return *this;
	}
};

struct PNRDataRecvFromLV3
{
	NetMsgHeader Header;
	NetMsgPNRSyncFromLV3 Data;
	NetMsgEnder Terminator;
	// 
	PNRDataRecvFromLV3()
	{
		setNetMsgID();
		setNetPacketSize();
	}

	void setNetMsgID()
	{
		xiffe::ConvertHelper::PaddingCharArray(Header.MsgID, sizeof(Header.MsgID),
			NET_MSG_TYPE_LV3SYNCToPN, ::strlen(NET_MSG_TYPE_LV3SYNCToPN));
	}

	void setMsgDateTime()
	{
		Header.setCurrentDateTime();
	}

	void setNetPacketSize()
	{
		Header.MsgSize = sizeof(Header) + sizeof(Data) + sizeof(Terminator);
	}
	void setTerminator()
	{
		this->Terminator = NetMsgEnder();
	}
	// 
	size_t NetPacketHeaderSize()
	{
		return sizeof(Header);
	}
	size_t NetPacketDataSize()
	{
		return sizeof(Data);
	}
	static inline void NetToHost(const PNRDataRecvFromLV3* NetData, PNRDataRecvFromLV3* HostData)
	{
		// header
		NetMsgHeader::NetToHost(NetData->Header, HostData->Header);
		// data
		HostData->Data.PulseSyncPN = FromBigEndian(NetData->Data.PulseSyncPN);
		HostData->Data.PlateIDNum = FromBigEndian(NetData->Data.PlateIDNum);
		HostData->Data.RecoPosID = FromBigEndian(NetData->Data.RecoPosID);
		HostData->Data.AskShoot = FromBigEndian(NetData->Data.AskShoot);

		int IDNum = std::min<short>(10, HostData->Data.PlateIDNum);
		for (int i = 0; i < IDNum; ++i)
		{
			memcpy(HostData->Data.PlateID[i], NetData->Data.PlateID[i], CHAR_LEN_PLATE_ID);
		}
		// 结束符 
		HostData->Terminator = NetData->Terminator;
	}
};

struct PNRDataSendToLV3
{
	NetMsgHeader Header;
	NetMsgPNRSyncToLV3 Data;
	NetMsgEnder Terminator;
	// 
	PNRDataSendToLV3()
	{
		setNetMsgID();
		setNetPacketSize();
	}

	void setNetMsgID()
	{
		xiffe::ConvertHelper::PaddingCharArray(Header.MsgID, sizeof(Header.MsgID),
			NET_MSG_TYPE_PNSYNCToLV3, ::strlen(NET_MSG_TYPE_PNSYNCToLV3));
	}
	//
	void setMsgDateTime()
	{
		Header.setCurrentDateTime();
	}
	// 
	void setNetPacketSize()
	{
		Header.MsgSize = sizeof(Header) + sizeof(Data) + sizeof(Terminator);
	}
	void setTerminator()
	{
		this->Terminator = NetMsgEnder();
	}
	// 
	size_t NetPacketSize()
	{
		return Header.MsgSize;
	}
	// 
	size_t NetPacketHeaderSize()
	{
		return sizeof(Header);
	}
	size_t NetPacketDataSize()
	{
		return sizeof(Data);
	}

	static inline void HostToNet(const PNRDataSendToLV3* HostData, PNRDataSendToLV3* NetData)
	{
		// header
		NetMsgHeader::HostToNet(HostData->Header, NetData->Header);
		// data

		NetData->Data.PulseSyncPN = ToBigEndian<short>(HostData->Data.PulseSyncPN);
		NetData->Data.PlateIDNum = ToBigEndian<short>(HostData->Data.PlateIDNum);
		NetData->Data.RecoPosID = ToBigEndian<short>(HostData->Data.RecoPosID);
		NetData->Data.sSparse1 = ToBigEndian<short>(HostData->Data.sSparse1);

		int IDNum = std::min<short>(10, HostData->Data.PlateIDNum);

		for (int i = 0; i < IDNum; ++i)
		{
			memcpy(NetData->Data.PlateID[i], HostData->Data.PlateID[i], CHAR_LEN_PLATE_ID);
		}

		NetData->Terminator = HostData->Terminator;
	}
};
//int ss = sizeof(PNRDataSendToLV3);
#pragma pack(pop)
// 将对齐方式还原
/*******************************************************************************/
/*******************************************************************************/
