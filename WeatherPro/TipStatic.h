#pragma once

#include <afxcmn.h>

class CTipStatic : public CStatic
{
public:
    // 设置警告信息并立即弹出
    void SetWarning(const CString& strText);

    // 清除警告信息
    void ClearWarning();

    void SetWarningColor(COLORREF clr);

    virtual void PreSubclassWindow() override;

protected:
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg LRESULT OnMouseHover(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnMouseLeave(WPARAM wParam, LPARAM lParam);
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnDestroy();

    afx_msg HBRUSH CtlColor(CDC* pDC, UINT nCtlColor);

    DECLARE_MESSAGE_MAP()

private:
    bool IsTipValid() const;
    void ShowTip();
    void HideTip();

private:
    CToolTipCtrl m_toolTip;
    TOOLINFO     m_ti = {};
    CString      m_strTipText;

    bool m_bTracking = false;  // 是否正在监听鼠标
    bool m_bAutoShow = false;  // 是否处于自动弹出状态
    bool m_bReady = false;     // 气泡是否初始化成功

    enum
    {
        TIMER_HIDE_TIP = 1,
        AUTO_SHOW_TIME = 3000,
        HOVER_TIME = 500
    };

    COLORREF m_clrWarning = RGB(200, 0, 0);
};
