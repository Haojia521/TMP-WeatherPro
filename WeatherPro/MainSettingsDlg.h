#pragma once
#include "afxdialogex.h"
#include "DataManager.h"
#include "TipStatic.h"

#include <WPCore/DataDef.h>

// MainSettingsDlg 对话框

class MainSettingsDlg : public CDialogEx
{
	DECLARE_DYNAMIC(MainSettingsDlg)

public:
	MainSettingsDlg(CWnd* pParent = nullptr);   // 标准构造函数
	virtual ~MainSettingsDlg();

// 对话框数据
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_DLG_SETTINGS };
#endif

protected:
	static constexpr UINT WM_CHECK_LOC_COMPATIBILITY{ WM_APP + 101 };
	afx_msg LRESULT OnCheckLocationCompatibility(WPARAM wParam, LPARAM lParam);

	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

	DECLARE_MESSAGE_MAP()

	CComboBox ctrl_combobox_data_source;
	CComboBox ctrl_combobox_weather_type;
	CComboBox ctrl_combobox_update_interval;
	BOOL bool_auto_locating;
	BOOL bool_show_info_in_tooltip;
	BOOL bool_draw_icon;
	BOOL bool_draw_alerts_notification_dot;
	BOOL bool_main_item_scroll_text;
	BOOL bool_main_item_keep_compact;
	BOOL bool_show_geo_coords_in_summary;
	BOOL bool_enable_dual_line_mode;
	BOOL bool_locating_once;
	int int_ldc_action;

	Location current_location;
	CString str_current_location;
	CTipStatic ctrl_staic_current_location;

	DataManager::Config GetConfigsFromUI();

	virtual void OnOK();
public:
	virtual BOOL OnInitDialog();
	afx_msg void OnBnClickedButtonSetLocation();
	afx_msg void OnBnClickedButtonOpenApiSettings();
	afx_msg void OnBnClickedButtonCheckErrorMsg();
	afx_msg void OnBnClickedButtonCheckAlertMsg();
	afx_msg void OnBnClickedButtonUpdateManually();
	afx_msg void OnBnClickedButtonAutoLocOptions();
	afx_msg void OnBnClickedButtonDonate();
	afx_msg void OnBnClickedButtonSetPinnedItems();
	afx_msg void OnBnClickedButtonVersion();
	afx_msg void OnBnClickedCheckMainItemScrollText();
	afx_msg void OnCbnSelchangeComboDataSource();
};
