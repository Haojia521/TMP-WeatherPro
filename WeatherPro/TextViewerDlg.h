#pragma once
#include "afxdialogex.h"


// TextViewerDlg 对话框

class TextViewerDlg : public CDialogEx
{
	DECLARE_DYNAMIC(TextViewerDlg)

public:
	TextViewerDlg(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~TextViewerDlg();

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_DLG_TEXT_VIEWER };
#endif

	static constexpr UINT WM_SET_EDIT_CURSOR_BEGIN{ WM_APP + 101 };
	static constexpr UINT WM_SET_EDIT_CURSOR_END{ WM_APP + 102 };

protected:
	afx_msg LRESULT OnSetEditCursorBegin(WPARAM, LPARAM);
	afx_msg LRESULT OnSetEditCursorEnd(WPARAM, LPARAM);
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

	DECLARE_MESSAGE_MAP()

	CEdit ctrl_edit_text_content;
	CSize min_window_size;
public:
	afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
	virtual BOOL OnInitDialog();

	bool set_edit_cursor_at_end{ false };

	CString str_title;
	CString str_text_content;
};
