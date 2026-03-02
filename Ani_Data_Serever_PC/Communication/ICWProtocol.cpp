///////////////////////////////////////////////////////////////////////////////
// FILE : ICWProtocol.cpp
// ICW通信协议解析与序列化实现
// 基于: 点灯检软件与ICW通信接口变更设计V1.1.docx
///////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "ICWProtocol.h"

///////////////////////////////////////////////////////////////////////////////
// 构造/析构
///////////////////////////////////////////////////////////////////////////////
CICWProtocol::CICWProtocol()
{
}

CICWProtocol::~CICWProtocol()
{
}

///////////////////////////////////////////////////////////////////////////////
// 消息类型判断
///////////////////////////////////////////////////////////////////////////////
BOOL CICWProtocol::IsSnapFN(const CString& strMsg)
{
    return strMsg.CompareNoCase(_T("SnapFN")) == 0 || 
           strMsg.CompareNoCase(_T("SnapFN@")) == 0;
}

BOOL CICWProtocol::IsHeartBeat(const CString& strMsg)
{
    return strMsg.CompareNoCase(_T("HeartBeat")) == 0 || 
           strMsg.CompareNoCase(_T("HeartBeat@")) == 0;
}

BOOL CICWProtocol::IsGetVersion(const CString& strMsg)
{
    return strMsg.CompareNoCase(_T("GetVersion")) == 0 || 
           strMsg.CompareNoCase(_T("GetVersion@")) == 0;
}

BOOL CICWProtocol::IsJsonMessage(const CString& strMsg)
{
    CString strTrim = strMsg;
    strTrim.Trim();
    return strTrim.GetLength() > 0 && strTrim[0] == _T('{');
}

///////////////////////////////////////////////////////////////////////////////
// JSON解析辅助方法 (简易实现，无需外部库)
///////////////////////////////////////////////////////////////////////////////
CString CICWProtocol::ExtractJsonValue(const CString& strJson, const CString& strKey)
{
    CString strSearch;
    strSearch.Format(_T("\"%s\""), strKey);
    
    int nPos = strJson.Find(strSearch);
    if (nPos == -1) return _T("");
    
    // 找到冒号
    nPos = strJson.Find(_T(':'), nPos + strSearch.GetLength());
    if (nPos == -1) return _T("");
    
    nPos++; // 跳过冒号
    
    // 跳过空白
    while (nPos < strJson.GetLength() && (strJson[nPos] == _T(' ') || strJson[nPos] == _T('\t')))
        nPos++;
    
    if (nPos >= strJson.GetLength()) return _T("");
    
    CString strValue;
    TCHAR chStart = strJson[nPos];
    
    if (chStart == _T('"'))
    {
        // 字符串值
        nPos++; // 跳过开始引号
        int nEnd = strJson.Find(_T('"'), nPos);
        if (nEnd != -1)
            strValue = strJson.Mid(nPos, nEnd - nPos);
    }
    else if (chStart == _T('['))
    {
        // 数组 - 返回整个数组内容包括括号
        int nDepth = 1;
        int nStart = nPos;
        nPos++;
        while (nPos < strJson.GetLength() && nDepth > 0)
        {
            if (strJson[nPos] == _T('[')) nDepth++;
            else if (strJson[nPos] == _T(']')) nDepth--;
            nPos++;
        }
        strValue = strJson.Mid(nStart, nPos - nStart);
    }
    else if (chStart == _T('{'))
    {
        // 对象
        int nDepth = 1;
        int nStart = nPos;
        nPos++;
        while (nPos < strJson.GetLength() && nDepth > 0)
        {
            if (strJson[nPos] == _T('{')) nDepth++;
            else if (strJson[nPos] == _T('}')) nDepth--;
            nPos++;
        }
        strValue = strJson.Mid(nStart, nPos - nStart);
    }
    else
    {
        // 数字或bool值
        int nEnd = nPos;
        while (nEnd < strJson.GetLength())
        {
            TCHAR ch = strJson[nEnd];
            if (ch == _T(',') || ch == _T('}') || ch == _T(']') || ch == _T('\r') || ch == _T('\n'))
                break;
            nEnd++;
        }
        strValue = strJson.Mid(nPos, nEnd - nPos);
        strValue.Trim();
    }
    
    return strValue;
}

int CICWProtocol::ExtractJsonInt(const CString& strJson, const CString& strKey)
{
    CString strValue = ExtractJsonValue(strJson, strKey);
    if (strValue.IsEmpty()) return 0;
    return _ttoi(strValue);
}

std::vector<CString> CICWProtocol::ExtractJsonArray(const CString& strJson, const CString& strArrayKey)
{
    std::vector<CString> items;
    
    CString strArray = ExtractJsonValue(strJson, strArrayKey);
    if (strArray.IsEmpty() || strArray[0] != _T('['))
        return items;
    
    // 解析数组中的每个对象
    int nPos = 1; // 跳过 '['
    while (nPos < strArray.GetLength())
    {
        // 找到对象开始
        int nObjStart = strArray.Find(_T('{'), nPos);
        if (nObjStart == -1) break;
        
        // 找到对象结束
        int nDepth = 1;
        int nObjEnd = nObjStart + 1;
        while (nObjEnd < strArray.GetLength() && nDepth > 0)
        {
            if (strArray[nObjEnd] == _T('{')) nDepth++;
            else if (strArray[nObjEnd] == _T('}')) nDepth--;
            nObjEnd++;
        }
        
        CString strObj = strArray.Mid(nObjStart, nObjEnd - nObjStart);
        items.push_back(strObj);
        nPos = nObjEnd;
    }
    
    return items;
}

///////////////////////////////////////////////////////////////////////////////
// 解析开始检测JSON
///////////////////////////////////////////////////////////////////////////////
BOOL CICWProtocol::ParseStartInfo(const CString& strJson, ICW_StartInfo& info)
{
    if (!IsJsonMessage(strJson))
        return FALSE;
    
    // 解析基本字段
    info.Action = ExtractJsonValue(strJson, _T("Action"));
    info.MaxProductCountPerJig = ExtractJsonInt(strJson, _T("MaxProductCountPerJig"));
    info.JigNumber = ExtractJsonInt(strJson, _T("JigNumber"));
    
    // 解析Products数组
    std::vector<CString> productObjs = ExtractJsonArray(strJson, _T("Products"));
    for (size_t i = 0; i < productObjs.size(); i++)
    {
        ICW_Product product;
        product.Position = ExtractJsonInt(productObjs[i], _T("Position"));
        product.Barcode = ExtractJsonValue(productObjs[i], _T("Barcode"));
        product.UniqueId = ExtractJsonValue(productObjs[i], _T("UniqueId"));
        info.Products.push_back(product);
    }
    
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////
// 序列化检测结束信息
///////////////////////////////////////////////////////////////////////////////
CString CICWProtocol::SerializeFinishInfo(const ICW_FinishInfo& info)
{
    CString strJson;
    strJson.Format(_T("{\r\n  \"Action\": \"%s\",\r\n  \"ProducResults\": [\r\n"), 
        info.Action);
    
    for (size_t i = 0; i < info.ProducResults.size(); i++)
    {
        CString strItem;
        strItem.Format(_T("    {\r\n      \"Position\": %d,\r\n      \"Result\": %d\r\n    }"),
            info.ProducResults[i].Position,
            info.ProducResults[i].Result);
        
        strJson += strItem;
        if (i < info.ProducResults.size() - 1)
            strJson += _T(",");
        strJson += _T("\r\n");
    }
    
    strJson += _T("  ]\r\n}");
    
    return strJson;
}

///////////////////////////////////////////////////////////////////////////////
// 序列化版本信息
///////////////////////////////////////////////////////////////////////////////
CString CICWProtocol::SerializeVersionInfo(const ICW_VersionInfo& info)
{
    CString strJson;
    strJson.Format(
        _T("{\r\n")
        _T("  \"AoiVersion\": \"%s\",\r\n")
        _T("  \"CurrentRecipe\": \"%s\",\r\n")
        _T("  \"RecipeVersion\": \"%s\",\r\n")
        _T("  \"JudgeGrade\": \"%s\"\r\n")
        _T("}"),
        info.AoiVersion,
        info.CurrentRecipe,
        info.RecipeVersion,
        info.JudgeGrade);
    
    return strJson;
}

///////////////////////////////////////////////////////////////////////////////
// 生成SnapFN消息
///////////////////////////////////////////////////////////////////////////////
CString CICWProtocol::MakeSnapFNMessage()
{
    return CString(ICW_MSG_SNAPFN);
}

///////////////////////////////////////////////////////////////////////////////
// 生成HeartBeat响应
///////////////////////////////////////////////////////////////////////////////
CString CICWProtocol::MakeHeartBeatResponse()
{
    return CString(_T("HeartBeatAck@"));
}

///////////////////////////////////////////////////////////////////////////////
// 分割接收缓冲区中的消息 (以@为分隔符)
// 返回: 完整消息数量
// remaining: 未完成的消息内容(没有分隔符的部分)
///////////////////////////////////////////////////////////////////////////////
int CICWProtocol::SplitMessages(const CString& strBuffer, std::vector<CString>& messages, CString& remaining)
{
    messages.clear();
    remaining.Empty();
    
    CString strTemp = strBuffer;
    int nPos = 0;
    
    while (TRUE)
    {
        int nDelimiter = strTemp.Find(_T('@'), nPos);
        if (nDelimiter == -1)
        {
            // 没有找到分隔符，剩余部分保留
            remaining = strTemp.Mid(nPos);
            break;
        }
        
        // 提取完整消息 (不包括@)
        CString strMsg = strTemp.Mid(nPos, nDelimiter - nPos);
        strMsg.Trim();
        
        if (!strMsg.IsEmpty())
        {
            messages.push_back(strMsg);
        }
        
        nPos = nDelimiter + 1; // 跳过@
    }
    
    return (int)messages.size();
}
