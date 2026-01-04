#pragma once

#include "xiffenet.pb.h"

using namespace xiffe::net;
using std::placeholders::_1;
using std::placeholders::_2;
using std::placeholders::_3;
using std::placeholders::_4;

typedef std::shared_ptr<xiffe::net::CKAnsLen> CKAnsLenPtr;
typedef std::shared_ptr<xiffe::net::CKAskLen> CkAskLenPtr;

typedef std::shared_ptr<xiffe::net::CKCarCtrl> CKCarCtrlPtr;
typedef std::shared_ptr<xiffe::net::CKCarState> CKCarStatePtr;
