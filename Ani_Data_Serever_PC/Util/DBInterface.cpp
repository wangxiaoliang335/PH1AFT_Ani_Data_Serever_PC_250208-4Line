///////////////////////////////////////////////////////////////////////////////
// FILE : DBInterface.cpp
// 数据库操作接口实现
///////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "DBInterface.h"
#include <objbase.h>

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

///////////////////////////////////////////////////////////////////////////////
// 全局实例
///////////////////////////////////////////////////////////////////////////////
static CDBInterface g_DBInterface;

CDBInterface& GetDBInterface()
{
    return g_DBInterface;
}

///////////////////////////////////////////////////////////////////////////////
// 构造/析构
///////////////////////////////////////////////////////////////////////////////
CDBInterface::CDBInterface()
    : m_bConnected(FALSE)
{
    InitializeCriticalSection(&m_csDB);
}

CDBInterface::~CDBInterface()
{
    Disconnect();
    DeleteCriticalSection(&m_csDB);
}

///////////////////////////////////////////////////////////////////////////////
// 连接数据库
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::Connect(const CString& strConnString)
{
    EnterCriticalSection(&m_csDB);
    
    if (m_bConnected)
    {
        Disconnect();
    }
    
    try
    {
        m_db.OpenEx(strConnString, CDatabase::noOdbcDialog);
        m_bConnected = TRUE;
        TRACE(_T("DBInterface: Connected to database\n"));
    }
    catch (CDBException* e)
    {
        m_strLastError = e->m_strError;
        TRACE(_T("DBInterface: Connection failed - %s\n"), m_strLastError);
        e->Delete();
        m_bConnected = FALSE;
    }
    
    LeaveCriticalSection(&m_csDB);
    return m_bConnected;
}

///////////////////////////////////////////////////////////////////////////////
// 断开连接
///////////////////////////////////////////////////////////////////////////////
void CDBInterface::Disconnect()
{
    EnterCriticalSection(&m_csDB);
    
    if (m_bConnected)
    {
        try
        {
            m_db.Close();
        }
        catch (CDBException* e)
        {
            e->Delete();
        }
        m_bConnected = FALSE;
    }
    
    LeaveCriticalSection(&m_csDB);
}

///////////////////////////////////////////////////////////////////////////////
// 执行SQL语句
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::ExecuteSQL(const CString& strSQL)
{
    if (!m_bConnected)
    {
        m_strLastError = _T("Not connected to database");
        return FALSE;
    }
    
    try
    {
        m_db.ExecuteSQL(strSQL);
        return TRUE;
    }
    catch (CDBException* e)
    {
        m_strLastError = e->m_strError;
        TRACE(_T("DBInterface: SQL Error - %s\nSQL: %s\n"), m_strLastError, strSQL);
        e->Delete();
        return FALSE;
    }
}

///////////////////////////////////////////////////////////////////////////////
// 生成GUID
///////////////////////////////////////////////////////////////////////////////
CString CDBInterface::GenerateGUID()
{
    GUID guid;
    CoCreateGuid(&guid);
    
    CString strGUID;
    strGUID.Format(_T("{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}"),
        guid.Data1, guid.Data2, guid.Data3,
        guid.Data4[0], guid.Data4[1], guid.Data4[2], guid.Data4[3],
        guid.Data4[4], guid.Data4[5], guid.Data4[6], guid.Data4[7]);
    
    return strGUID;
}

///////////////////////////////////////////////////////////////////////////////
// 转义SQL字符串
///////////////////////////////////////////////////////////////////////////////
CString CDBInterface::EscapeString(const CString& str)
{
    CString result = str;
    result.Replace(_T("'"), _T("''"));
    return result;
}

///////////////////////////////////////////////////////////////////////////////
// 插入检测结果
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::InsertInspectionResult(const CInspectionResult& result)
{
    EnterCriticalSection(&m_csDB);
    
    CString strSQL;
    strSQL.Format(
        _T("INSERT INTO IVS_LCD_InspectionResult ")
        _T("(GUID, ScreenID, DeviceID, PlatformID, ModelName, UniqueID, MarkID, MainAoiFixID, ")
        _T("StartTime, StopTime, Status, AOIResult, ")
        _T("LocateShiftX, LocateShiftY, LocateAngle, ")
        _T("RawImageXLen, RawImageYLen, GridImageXLen, GridImageYLen, ")
        _T("PanelPhysicalXLen, PanelPhysicalYLen, ")
        _T("Code_AOI, Grade_AOI, Level_AOI, DefClass_AOI, DefName_AOI, ")
        _T("OperatorID, XMLInfo) ")
        _T("VALUES ")
        _T("('%s', '%s', '%s', %d, '%s', '%s', '%s', '%s', ")
        _T("'%s', '%s', '%s', '%s', ")
        _T("%f, %f, %f, ")
        _T("%d, %d, %d, %d, ")
        _T("%f, %f, ")
        _T("'%s', '%s', '%s', '%s', '%s', ")
        _T("'%s', '%s')"),
        EscapeString(result.GUID),
        EscapeString(result.ScreenID),
        EscapeString(result.DeviceID),
        result.PlatformID,
        EscapeString(result.ModelName),
        EscapeString(result.UniqueID),
        EscapeString(result.MarkID),
        EscapeString(result.MainAoiFixID),
        result.StartTime.Format(_T("%Y-%m-%d %H:%M:%S")),
        result.StopTime.Format(_T("%Y-%m-%d %H:%M:%S")),
        EscapeString(result.Status),
        EscapeString(result.AOIResult),
        result.LocateShiftX,
        result.LocateShiftY,
        result.LocateAngle,
        result.RawImageXLen,
        result.RawImageYLen,
        result.GridImageXLen,
        result.GridImageYLen,
        result.PanelPhysicalXLen,
        result.PanelPhysicalYLen,
        EscapeString(result.Code_AOI),
        EscapeString(result.Grade_AOI),
        EscapeString(result.Level_AOI),
        EscapeString(result.DefClass_AOI),
        EscapeString(result.DefName_AOI),
        EscapeString(result.OperatorID),
        EscapeString(result.XMLInfo));
    
    BOOL bRet = ExecuteSQL(strSQL);
    LeaveCriticalSection(&m_csDB);
    return bRet;
}

///////////////////////////////////////////////////////////////////////////////
// 更新人工复判结果
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::UpdateManualReviewResult(const CString& strGUID,
                                             const CString& strResult,
                                             const CString& strCode,
                                             const CString& strGrade,
                                             const CString& strOperator)
{
    EnterCriticalSection(&m_csDB);
    
    CString strSQL;
    strSQL.Format(
        _T("UPDATE IVS_LCD_InspectionResult SET ")
        _T("ReviewResult_Worker = '%s', ")
        _T("Code_ManualReview = '%s', ")
        _T("Grade_ManualReview = '%s', ")
        _T("Operator_ManualReview = '%s', ")
        _T("StopTime_ManualReview = GETDATE() ")
        _T("WHERE GUID = '%s'"),
        EscapeString(strResult),
        EscapeString(strCode),
        EscapeString(strGrade),
        EscapeString(strOperator),
        EscapeString(strGUID));
    
    BOOL bRet = ExecuteSQL(strSQL);
    LeaveCriticalSection(&m_csDB);
    return bRet;
}

///////////////////////////////////////////////////////////////////////////////
// 更新自动复检结果
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::UpdateAutoReviewResult(const CString& strGUID,
                                           const CString& strResult,
                                           const CString& strCode,
                                           const CString& strGrade)
{
    EnterCriticalSection(&m_csDB);
    
    CString strSQL;
    strSQL.Format(
        _T("UPDATE IVS_LCD_InspectionResult SET ")
        _T("ReviewResult_Machine = '%s', ")
        _T("Code_AutoReview = '%s', ")
        _T("Grade_AutoReview = '%s', ")
        _T("StopTime_AutoReview = GETDATE() ")
        _T("WHERE GUID = '%s'"),
        EscapeString(strResult),
        EscapeString(strCode),
        EscapeString(strGrade),
        EscapeString(strGUID));
    
    BOOL bRet = ExecuteSQL(strSQL);
    LeaveCriticalSection(&m_csDB);
    return bRet;
}

///////////////////////////////////////////////////////////////////////////////
// 插入缺陷记录
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::InsertDefectInfo(const CDefectInfo& defect)
{
    EnterCriticalSection(&m_csDB);
    
    CString strSQL;
    strSQL.Format(
        _T("INSERT INTO IVS_LCD_AOIResult ")
        _T("(GUID_IVS_LCD_InspectionResult, DefectIndex, Type, PatternID, PatternName, InspType, ")
        _T("Pos_x, Pos_y, Pos_width, Pos_height, ")
        _T("TrueSize, TrueDiameter, TrueLongSize, TrueShortSize, ")
        _T("GrayScale, GrayScale_BK, GrayScaleDiff, GrayscaleMean, GrayscaleMin, GrayscaleMax, ")
        _T("Area, Roundness, MajorAxisAngle, JND, ")
        _T("Layer, Code_AOI, Grade_AOI, Level_AOI, ImagePath, XMLInfo) ")
        _T("VALUES ")
        _T("('%s', %d, '%s', %d, '%s', '%s', ")
        _T("%d, %d, %d, %d, ")
        _T("%f, %f, %f, %f, ")
        _T("%f, %f, %f, %f, %f, %f, ")
        _T("%d, %f, %f, %f, ")
        _T("'%s', '%s', '%s', '%s', '%s', '%s')"),
        EscapeString(defect.GUID_Parent),
        defect.DefectIndex,
        EscapeString(defect.Type),
        defect.PatternID,
        EscapeString(defect.PatternName),
        EscapeString(defect.InspType),
        defect.Pos_x,
        defect.Pos_y,
        defect.Pos_width,
        defect.Pos_height,
        defect.TrueSize,
        defect.TrueDiameter,
        defect.TrueLongSize,
        defect.TrueShortSize,
        defect.GrayScale,
        defect.GrayScale_BK,
        defect.GrayScaleDiff,
        defect.GrayscaleMean,
        defect.GrayscaleMin,
        defect.GrayscaleMax,
        defect.Area,
        defect.Roundness,
        defect.MajorAxisAngle,
        defect.JND,
        EscapeString(defect.Layer),
        EscapeString(defect.Code_AOI),
        EscapeString(defect.Grade_AOI),
        EscapeString(defect.Level_AOI),
        EscapeString(defect.ImagePath),
        EscapeString(defect.XMLInfo));
    
    BOOL bRet = ExecuteSQL(strSQL);
    LeaveCriticalSection(&m_csDB);
    return bRet;
}

///////////////////////////////////////////////////////////////////////////////
// 批量插入缺陷记录
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::InsertDefectInfoBatch(const CDefectInfoList& defects)
{
    for (size_t i = 0; i < defects.size(); i++)
    {
        if (!InsertDefectInfo(defects[i]))
        {
            return FALSE;
        }
    }
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////
// 查询缺陷
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::QueryDefectsByParentGUID(const CString& strParentGUID, CDefectInfoList& defects)
{
    defects.clear();
    
    if (!m_bConnected)
    {
        m_strLastError = _T("Not connected to database");
        return FALSE;
    }
    
    EnterCriticalSection(&m_csDB);
    
    try
    {
        CString strSQL;
        strSQL.Format(
            _T("SELECT * FROM IVS_LCD_AOIResult WHERE GUID_IVS_LCD_InspectionResult = '%s' ORDER BY DefectIndex"),
            EscapeString(strParentGUID));
        
        CRecordset rs(&m_db);
        rs.Open(CRecordset::forwardOnly, strSQL, CRecordset::readOnly);
        
        while (!rs.IsEOF())
        {
            CDefectInfo defect;
            CDBVariant var;
            
            rs.GetFieldValue(_T("DefectIndex"), var);
            defect.DefectIndex = (var.m_dwType != DBVT_NULL) ? var.m_iVal : 0;
            
            rs.GetFieldValue(_T("Type"), defect.Type);
            rs.GetFieldValue(_T("PatternName"), defect.PatternName);
            
            rs.GetFieldValue(_T("Pos_x"), var);
            defect.Pos_x = (var.m_dwType != DBVT_NULL) ? var.m_iVal : 0;
            
            rs.GetFieldValue(_T("Pos_y"), var);
            defect.Pos_y = (var.m_dwType != DBVT_NULL) ? var.m_iVal : 0;
            
            rs.GetFieldValue(_T("TrueSize"), var);
            defect.TrueSize = (var.m_dwType != DBVT_NULL) ? var.m_dblVal : 0.0;
            
            rs.GetFieldValue(_T("ImagePath"), defect.ImagePath);
            rs.GetFieldValue(_T("Code_AOI"), defect.Code_AOI);
            rs.GetFieldValue(_T("Grade_AOI"), defect.Grade_AOI);
            
            defect.GUID_Parent = strParentGUID;
            defects.push_back(defect);
            
            rs.MoveNext();
        }
        
        rs.Close();
    }
    catch (CDBException* e)
    {
        m_strLastError = e->m_strError;
        e->Delete();
        LeaveCriticalSection(&m_csDB);
        return FALSE;
    }
    
    LeaveCriticalSection(&m_csDB);
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////
// 删除缺陷
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::DeleteDefectsByParentGUID(const CString& strParentGUID)
{
    EnterCriticalSection(&m_csDB);
    
    CString strSQL;
    strSQL.Format(
        _T("DELETE FROM IVS_LCD_AOIResult WHERE GUID_IVS_LCD_InspectionResult = '%s'"),
        EscapeString(strParentGUID));
    
    BOOL bRet = ExecuteSQL(strSQL);
    LeaveCriticalSection(&m_csDB);
    return bRet;
}

///////////////////////////////////////////////////////////////////////////////
// 按GUID查询
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::QueryByGUID(const CString& strGUID, CInspectionResult& result)
{
    if (!m_bConnected)
    {
        m_strLastError = _T("Not connected to database");
        return FALSE;
    }
    
    EnterCriticalSection(&m_csDB);
    
    try
    {
        CString strSQL;
        strSQL.Format(
            _T("SELECT * FROM IVS_LCD_InspectionResult WHERE GUID = '%s'"),
            EscapeString(strGUID));
        
        CRecordset rs(&m_db);
        rs.Open(CRecordset::forwardOnly, strSQL, CRecordset::readOnly);
        
        if (rs.IsEOF())
        {
            rs.Close();
            LeaveCriticalSection(&m_csDB);
            return FALSE;
        }
        
        // 读取字段
        rs.GetFieldValue(_T("GUID"), result.GUID);
        rs.GetFieldValue(_T("ScreenID"), result.ScreenID);
        rs.GetFieldValue(_T("DeviceID"), result.DeviceID);
        rs.GetFieldValue(_T("UniqueID"), result.UniqueID);
        rs.GetFieldValue(_T("AOIResult"), result.AOIResult);
        rs.GetFieldValue(_T("Grade_AOI"), result.Grade_AOI);
        
        rs.Close();
    }
    catch (CDBException* e)
    {
        m_strLastError = e->m_strError;
        e->Delete();
        LeaveCriticalSection(&m_csDB);
        return FALSE;
    }
    
    LeaveCriticalSection(&m_csDB);
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////
// 按UniqueID查询
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::QueryByUniqueID(const CString& strUniqueID, CInspectionResult& result)
{
    if (!m_bConnected)
    {
        m_strLastError = _T("Not connected to database");
        return FALSE;
    }
    
    EnterCriticalSection(&m_csDB);
    
    try
    {
        CString strSQL;
        strSQL.Format(
            _T("SELECT TOP 1 * FROM IVS_LCD_InspectionResult WHERE UniqueID = '%s' ORDER BY SysID DESC"),
            EscapeString(strUniqueID));
        
        CRecordset rs(&m_db);
        rs.Open(CRecordset::forwardOnly, strSQL, CRecordset::readOnly);
        
        if (rs.IsEOF())
        {
            rs.Close();
            LeaveCriticalSection(&m_csDB);
            return FALSE;
        }
        
        rs.GetFieldValue(_T("GUID"), result.GUID);
        rs.GetFieldValue(_T("ScreenID"), result.ScreenID);
        rs.GetFieldValue(_T("UniqueID"), result.UniqueID);
        rs.GetFieldValue(_T("AOIResult"), result.AOIResult);
        
        rs.Close();
    }
    catch (CDBException* e)
    {
        m_strLastError = e->m_strError;
        e->Delete();
        LeaveCriticalSection(&m_csDB);
        return FALSE;
    }
    
    LeaveCriticalSection(&m_csDB);
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////
// 按屏二维码查询
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::QueryByScreenID(const CString& strScreenID, CInspectionResultList& results)
{
    results.clear();
    
    if (!m_bConnected)
    {
        m_strLastError = _T("Not connected to database");
        return FALSE;
    }
    
    EnterCriticalSection(&m_csDB);
    
    try
    {
        CString strSQL;
        strSQL.Format(
            _T("SELECT * FROM IVS_LCD_InspectionResult WHERE ScreenID = '%s' ORDER BY StartTime DESC"),
            EscapeString(strScreenID));
        
        CRecordset rs(&m_db);
        rs.Open(CRecordset::forwardOnly, strSQL, CRecordset::readOnly);
        
        while (!rs.IsEOF())
        {
            CInspectionResult result;
            rs.GetFieldValue(_T("GUID"), result.GUID);
            rs.GetFieldValue(_T("ScreenID"), result.ScreenID);
            rs.GetFieldValue(_T("UniqueID"), result.UniqueID);
            rs.GetFieldValue(_T("AOIResult"), result.AOIResult);
            rs.GetFieldValue(_T("Grade_AOI"), result.Grade_AOI);
            
            results.push_back(result);
            rs.MoveNext();
        }
        
        rs.Close();
    }
    catch (CDBException* e)
    {
        m_strLastError = e->m_strError;
        e->Delete();
        LeaveCriticalSection(&m_csDB);
        return FALSE;
    }
    
    LeaveCriticalSection(&m_csDB);
    return TRUE;
}

///////////////////////////////////////////////////////////////////////////////
// 其他方法的存根实现
///////////////////////////////////////////////////////////////////////////////
BOOL CDBInterface::UpdateInspectionResult(const CInspectionResult& result)
{
    // TODO: 实现完整更新
    return FALSE;
}

BOOL CDBInterface::QueryByDateRange(const COleDateTime& dtStart,
                                     const COleDateTime& dtEnd,
                                     CInspectionResultList& results)
{
    // TODO: 实现日期范围查询
    return FALSE;
}

BOOL CDBInterface::GetDailyStatistics(const COleDateTime& dtStart,
                                       const COleDateTime& dtEnd,
                                       std::vector<DailyStatistics>& stats)
{
    // TODO: 实现统计查询
    return FALSE;
}

BOOL CDBInterface::GetDefectTypeDistribution(const CString& strParentGUID,
                                              std::vector<DefectTypeCount>& distribution)
{
    // TODO: 实现缺陷类型统计
    return FALSE;
}
