#pragma once
///////////////////////////////////////////////////////////////////////////////
// FILE : DBInterface.h
// 数据库操作接口
// 用于检测结果和缺陷信息的数据库读写
///////////////////////////////////////////////////////////////////////////////

#ifndef _DB_INTERFACE_H_
#define _DB_INTERFACE_H_

#include "DataModels.h"
#include <afxdb.h>

///////////////////////////////////////////////////////////////////////////////
// 数据库接口类
///////////////////////////////////////////////////////////////////////////////
class CDBInterface
{
public:
    CDBInterface();
    virtual ~CDBInterface();
    
    // ===== 连接管理 =====
    
    // 连接数据库
    // strConnString: ODBC连接字符串或DSN
    BOOL Connect(const CString& strConnString);
    
    // 断开连接
    void Disconnect();
    
    // 是否已连接
    BOOL IsConnected() const { return m_bConnected; }
    
    // ===== 检测结果操作 =====
    
    // 插入检测结果
    BOOL InsertInspectionResult(const CInspectionResult& result);
    
    // 更新检测结果
    BOOL UpdateInspectionResult(const CInspectionResult& result);
    
    // 更新人工复判结果
    BOOL UpdateManualReviewResult(const CString& strGUID, 
                                   const CString& strResult,
                                   const CString& strCode,
                                   const CString& strGrade,
                                   const CString& strOperator);
    
    // 更新自动复检结果
    BOOL UpdateAutoReviewResult(const CString& strGUID,
                                 const CString& strResult,
                                 const CString& strCode,
                                 const CString& strGrade);
    
    // 按GUID查询
    BOOL QueryByGUID(const CString& strGUID, CInspectionResult& result);
    
    // 按屏二维码查询
    BOOL QueryByScreenID(const CString& strScreenID, CInspectionResultList& results);
    
    // 按UniqueID查询
    BOOL QueryByUniqueID(const CString& strUniqueID, CInspectionResult& result);
    
    // 按日期范围查询
    BOOL QueryByDateRange(const COleDateTime& dtStart, 
                          const COleDateTime& dtEnd,
                          CInspectionResultList& results);
    
    // ===== 缺陷操作 =====
    
    // 插入缺陷记录
    BOOL InsertDefectInfo(const CDefectInfo& defect);
    
    // 批量插入缺陷记录
    BOOL InsertDefectInfoBatch(const CDefectInfoList& defects);
    
    // 更新缺陷复判结果
    BOOL UpdateDefectReviewResult(int nSysID,
                                   const CString& strResult,
                                   const CString& strCode,
                                   const CString& strGrade);
    
    // 查询指定屏的所有缺陷
    BOOL QueryDefectsByParentGUID(const CString& strParentGUID, CDefectInfoList& defects);
    
    // 删除指定屏的所有缺陷
    BOOL DeleteDefectsByParentGUID(const CString& strParentGUID);
    
    // ===== 统计查询 =====
    
    // 按日期统计检测数量
    struct DailyStatistics
    {
        CString Date;
        int TotalCount;
        int OKCount;
        int NGCount;
    };
    BOOL GetDailyStatistics(const COleDateTime& dtStart,
                            const COleDateTime& dtEnd,
                            std::vector<DailyStatistics>& stats);
    
    // 获取缺陷类型分布
    struct DefectTypeCount
    {
        CString Type;
        int Count;
    };
    BOOL GetDefectTypeDistribution(const CString& strParentGUID,
                                    std::vector<DefectTypeCount>& distribution);
    
    // ===== 工具方法 =====
    
    // 获取最后错误信息
    CString GetLastError() const { return m_strLastError; }
    
    // 生成新GUID
    static CString GenerateGUID();
    
    // 转义SQL字符串
    static CString EscapeString(const CString& str);

protected:
    // 执行SQL语句
    BOOL ExecuteSQL(const CString& strSQL);
    
    // 执行查询
    BOOL ExecuteQuery(const CString& strSQL, CRecordset& rs);
    
private:
    CDatabase m_db;
    BOOL m_bConnected;
    CString m_strLastError;
    CRITICAL_SECTION m_csDB;    // 数据库操作锁
};

///////////////////////////////////////////////////////////////////////////////
// 全局数据库接口实例
///////////////////////////////////////////////////////////////////////////////
CDBInterface& GetDBInterface();

#endif // _DB_INTERFACE_H_
