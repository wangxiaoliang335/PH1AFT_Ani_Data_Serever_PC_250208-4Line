///////////////////////////////////////////////////////////////////////////////
// FILE : ICWCommManager.cpp
// ICW通信管理器实现
///////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "ICWCommManager.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

///////////////////////////////////////////////////////////////////////////////
// 构造/析构
///////////////////////////////////////////////////////////////////////////////
CICWCommManager::CICWCommManager()
    : m_bRunning(FALSE)
    , m_hParentWnd(NULL)
    , m_cbStart(nullptr)
    , m_cbSnapFN(nullptr)
    , m_cbHeartBeat(nullptr)
    , m_cbGetVersion(nullptr)
{
    InitializeCriticalSection(&m_csRecv);
    InitializeCriticalSection(&m_csSend);
}

CICWCommManager::~CICWCommManager()
{
    StopServer();
    DeleteCriticalSection(&m_csRecv);
    DeleteCriticalSection(&m_csSend);
}

///////////////////////////////////////////////////////////////////////////////
// 启动TCP服务器
///////////////////////////////////////////////////////////////////////////////
BOOL CICWCommManager::StartServer(LPCTSTR strPort)
{
    if (m_bRunning)
    {
        TRACE(_T("ICWCommManager: Server already running\n"));
        return TRUE;
    }
    
    // 创建TCP服务器Socket
    SetServerState(TRUE);
    
    if (!CreateSocket(strPort, AF_INET, SOCK_STREAM, 0))
    {
        TRACE(_T("ICWCommManager: Failed to create server socket on port %s\n"), strPort);
        return FALSE;
    }
    
    // 启动监听线程
    if (!WatchComm())
    {
        TRACE(_T("ICWCommManager: Failed to start watch thread\n"));
        CloseComm();
        return FALSE;
    }
    
    m_bRunning = TRUE;
    m_strRecvBuffer.Empty();
    
    TRACE(_T("ICWCommManager: Server started on port %s\n"), strPort);
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////
// 停止服务器
///////////////////////////////////////////////////////////////////////////////
void CICWCommManager::StopServer()
{
    if (!m_bRunning)
        return;
    
    m_bRunning = FALSE;
    StopComm();
    CloseComm();
    
    EnterCriticalSection(&m_csRecv);
    m_strRecvBuffer.Empty();
    LeaveCriticalSection(&m_csRecv);
    
    TRACE(_T("ICWCommManager: Server stopped\n"));
}

///////////////////////////////////////////////////////////////////////////////
// 发送采图完成通知
///////////////////////////////////////////////////////////////////////////////
BOOL CICWCommManager::SendSnapFN()
{
    return SendMessage(CICWProtocol::MakeSnapFNMessage());
}

///////////////////////////////////////////////////////////////////////////////
// 发送检测结束信息
///////////////////////////////////////////////////////////////////////////////
BOOL CICWCommManager::SendFinishInfo(const ICW_FinishInfo& info)
{
    CString strJson = CICWProtocol::SerializeFinishInfo(info);
    return SendMessage(strJson);
}

///////////////////////////////////////////////////////////////////////////////
// 发送版本信息
///////////////////////////////////////////////////////////////////////////////
BOOL CICWCommManager::SendVersionInfo(const ICW_VersionInfo& info)
{
    CString strJson = CICWProtocol::SerializeVersionInfo(info);
    return SendMessage(strJson);
}

///////////////////////////////////////////////////////////////////////////////
// 发送原始字符串消息
///////////////////////////////////////////////////////////////////////////////
BOOL CICWCommManager::SendMessage(const CString& strMsg)
{
    if (!IsOpen())
    {
        TRACE(_T("ICWCommManager: Socket not open\n"));
        return FALSE;
    }
    
    EnterCriticalSection(&m_csSend);
    
    CString strSend = strMsg;
    // 确保消息以@结尾
    if (!strSend.IsEmpty() && strSend.Right(1) != _T("@"))
    {
        strSend += _T("@");
    }
    
    // 转换为ANSI发送 (ICW可能期望ANSI编码)
    CStringA strSendA(strSend);
    DWORD dwWritten = WriteComm((LPBYTE)(LPCSTR)strSendA, strSendA.GetLength(), 5000);
    
    LeaveCriticalSection(&m_csSend);
    
    BOOL bSuccess = (dwWritten == (DWORD)strSendA.GetLength());
    if (bSuccess)
    {
        TRACE(_T("ICWCommManager: Sent message: %s\n"), strSend);
    }
    else
    {
        TRACE(_T("ICWCommManager: Failed to send message\n"));
    }
    
    return bSuccess;
}

///////////////////////////////////////////////////////////////////////////////
// 数据接收处理 (被CSocketComm调用)
///////////////////////////////////////////////////////////////////////////////
void CICWCommManager::OnDataReceived(const LPBYTE lpBuffer, DWORD dwCount)
{
    if (dwCount == 0 || lpBuffer == NULL)
        return;
    
    EnterCriticalSection(&m_csRecv);
    
    // 将接收的数据追加到缓冲区
    CStringA strDataA((LPCSTR)lpBuffer, dwCount);
    CString strData(strDataA);
    m_strRecvBuffer += strData;
    
    TRACE(_T("ICWCommManager: Received %d bytes: %s\n"), dwCount, strData);
    
    // 分割消息
    std::vector<CString> messages;
    CString remaining;
    CICWProtocol::SplitMessages(m_strRecvBuffer, messages, remaining);
    m_strRecvBuffer = remaining;
    
    LeaveCriticalSection(&m_csRecv);
    
    // 处理每个完整消息
    for (size_t i = 0; i < messages.size(); i++)
    {
        ProcessMessage(messages[i]);
    }
}

///////////////////////////////////////////////////////////////////////////////
// 事件处理
///////////////////////////////////////////////////////////////////////////////
void CICWCommManager::OnEvent(UINT uEvent, LPVOID lpvData)
{
    switch (uEvent)
    {
    case EVT_CONSUCCESS:
        TRACE(_T("ICWCommManager: Client connected\n"));
        if (m_hParentWnd)
        {
            ::PostMessage(m_hParentWnd, WM_ICW_CONNECTED, 0, 0);
        }
        break;
        
    case EVT_CONDROP:
        TRACE(_T("ICWCommManager: Client disconnected\n"));
        if (m_hParentWnd)
        {
            ::PostMessage(m_hParentWnd, WM_ICW_DISCONNECTED, 0, 0);
        }
        // 清空接收缓冲区
        EnterCriticalSection(&m_csRecv);
        m_strRecvBuffer.Empty();
        LeaveCriticalSection(&m_csRecv);
        break;
        
    case EVT_CONFAILURE:
        TRACE(_T("ICWCommManager: Connection failure\n"));
        if (m_hParentWnd)
        {
            ::PostMessage(m_hParentWnd, WM_ICW_ERROR, 0, 0);
        }
        break;
    }
}

///////////////////////////////////////////////////////////////////////////////
// 处理接收到的完整消息
///////////////////////////////////////////////////////////////////////////////
void CICWCommManager::ProcessMessage(const CString& strMsg)
{
    CString strTrimmed = strMsg;
    strTrimmed.Trim();
    
    if (strTrimmed.IsEmpty())
        return;
    
    TRACE(_T("ICWCommManager: Processing message: %s\n"), strTrimmed);
    
    // 心跳消息
    if (CICWProtocol::IsHeartBeat(strTrimmed))
    {
        TRACE(_T("ICWCommManager: HeartBeat received\n"));
        // 发送心跳响应
        SendMessage(CICWProtocol::MakeHeartBeatResponse());
        if (m_cbHeartBeat)
        {
            m_cbHeartBeat();
        }
        return;
    }
    
    // 版本查询
    if (CICWProtocol::IsGetVersion(strTrimmed))
    {
        TRACE(_T("ICWCommManager: GetVersion received\n"));
        if (m_cbGetVersion)
        {
            ICW_VersionInfo versionInfo = m_cbGetVersion();
            SendVersionInfo(versionInfo);
        }
        return;
    }
    
    // SnapFN消息 (如果ICW也发送此消息)
    if (CICWProtocol::IsSnapFN(strTrimmed))
    {
        TRACE(_T("ICWCommManager: SnapFN received\n"));
        if (m_cbSnapFN)
        {
            m_cbSnapFN();
        }
        return;
    }
    
    // JSON消息 - 开始检测
    if (CICWProtocol::IsJsonMessage(strTrimmed))
    {
        ICW_StartInfo startInfo;
        if (CICWProtocol::ParseStartInfo(strTrimmed, startInfo))
        {
            TRACE(_T("ICWCommManager: StartInfo parsed - Action: %s, JigNumber: %d, Products: %d\n"),
                startInfo.Action, startInfo.JigNumber, (int)startInfo.Products.size());
            
            if (m_cbStart)
            {
                m_cbStart(startInfo);
            }
            
            if (m_hParentWnd)
            {
                // 通知父窗口 (可以传递指针或复制数据)
                ::PostMessage(m_hParentWnd, WM_ICW_START_INFO, 0, 0);
            }
        }
        else
        {
            TRACE(_T("ICWCommManager: Failed to parse JSON: %s\n"), strTrimmed);
        }
        return;
    }
    
    TRACE(_T("ICWCommManager: Unknown message: %s\n"), strTrimmed);
}
