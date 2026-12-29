#include "pch.h"
#include "TipStatic.h"

BEGIN_MESSAGE_MAP(CTipStatic, CStatic)
    ON_WM_MOUSEMOVE()
    ON_MESSAGE(WM_MOUSEHOVER, &CTipStatic::OnMouseHover)
    ON_MESSAGE(WM_MOUSELEAVE, &CTipStatic::OnMouseLeave)
    ON_WM_TIMER()
    ON_WM_DESTROY()
    ON_WM_CTLCOLOR_REFLECT()
END_MESSAGE_MAP()

void CTipStatic::PreSubclassWindow()
{
    CStatic::PreSubclassWindow();

    // 让静态文本能够接收鼠标消息
    ModifyStyle(0, SS_NOTIFY);

    // 创建气泡提示控件
    if (!m_toolTip.Create(this, TTS_ALWAYSTIP | TTS_NOPREFIX))
    {
        return;
    }

    // 设置最大宽度，支持自动换行
    m_toolTip.SetMaxTipWidth(350);

    // 设置气泡标题和警告图标
    //m_toolTip.SetTitle(TTI_WARNING, _T("设置提示"));

    // 注册一个跟踪模式的 Tool
    m_ti.cbSize = sizeof(TOOLINFO);
    m_ti.uFlags = TTF_TRACK | TTF_ABSOLUTE;
    m_ti.hwnd = GetSafeHwnd();
    m_ti.uId = 1;
    m_ti.lpszText = const_cast<LPTSTR>(
        m_strTipText.GetString());

    m_bReady = m_toolTip.SendMessage(
        TTM_ADDTOOL, 0, (LPARAM)&m_ti) != FALSE;
}

void CTipStatic::SetWarning(const CString& strText)
{
    if (!IsTipValid())
        return;

    if (strText.IsEmpty())
    {
        ClearWarning();
        return;
    }

    // 关闭上一次提示
    KillTimer(TIMER_HIDE_TIP);
    HideTip();

    // 保存提示文字
    m_strTipText = strText;

    // 重绘静态文本，显示警告颜色
    Invalidate();

    // 更新唯一一个 TOOLINFO
    m_ti.lpszText = const_cast<LPTSTR>(
        m_strTipText.GetString());

    // 通知气泡控件更新文字
    m_toolTip.SendMessage(
        TTM_UPDATETIPTEXT, 0, (LPARAM)&m_ti);

    // 立即弹出气泡
    m_bAutoShow = true;
    ShowTip();

    // 3秒后自动隐藏
    if (!SetTimer(TIMER_HIDE_TIP, AUTO_SHOW_TIME, nullptr))
    {
        m_bAutoShow = false;
        HideTip();
    }
}

void CTipStatic::ShowTip()
{
    if (!IsTipValid() || m_strTipText.IsEmpty())
        return;

    CRect rect;
    GetWindowRect(&rect);

    // 静态文本底部中央
    int x = rect.left;
    int y = rect.bottom + 5;

    // 设置气泡位置
    m_toolTip.SendMessage(
        TTM_TRACKPOSITION,
        0,
        MAKELPARAM(x, y));

    // 显示气泡
    m_toolTip.SendMessage(
        TTM_TRACKACTIVATE,
        TRUE,
        (LPARAM)&m_ti);
}

void CTipStatic::HideTip()
{
    if (!IsTipValid())
        return;

    m_toolTip.SendMessage(
        TTM_TRACKACTIVATE,
        FALSE,
        (LPARAM)&m_ti);
}

void CTipStatic::OnMouseMove(UINT nFlags, CPoint point)
{
    if (!m_bTracking && !m_strTipText.IsEmpty())
    {
        TRACKMOUSEEVENT tme = {};

        tme.cbSize = sizeof(TRACKMOUSEEVENT);
        tme.dwFlags = TME_HOVER | TME_LEAVE;
        tme.hwndTrack = GetSafeHwnd();
        tme.dwHoverTime = HOVER_TIME;

        m_bTracking = ::TrackMouseEvent(&tme) != FALSE;
    }

    CStatic::OnMouseMove(nFlags, point);
}

LRESULT CTipStatic::OnMouseHover(WPARAM, LPARAM)
{
    // 自动弹出期间不重复显示
    if (!m_bAutoShow && !m_strTipText.IsEmpty())
    {
        ShowTip();
    }

    return 0;
}

LRESULT CTipStatic::OnMouseLeave(WPARAM, LPARAM)
{
    m_bTracking = false;

    // 自动弹出的气泡由定时器负责隐藏
    if (!m_bAutoShow)
    {
        HideTip();
    }

    return 0;
}

void CTipStatic::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == TIMER_HIDE_TIP)
    {
        KillTimer(TIMER_HIDE_TIP);

        m_bAutoShow = false;
        HideTip();

        return;
    }

    CStatic::OnTimer(nIDEvent);
}

void CTipStatic::ClearWarning()
{
    KillTimer(TIMER_HIDE_TIP);

    m_bAutoShow = false;

    HideTip();

    m_strTipText.Empty();
    m_ti.lpszText = nullptr;

    // 重绘静态文本，恢复默认颜色
    Invalidate();

    // 取消尚未完成的鼠标跟踪
    if (m_bTracking)
    {
        TRACKMOUSEEVENT tme = {};

        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_CANCEL | TME_HOVER | TME_LEAVE;
        tme.hwndTrack = GetSafeHwnd();

        ::TrackMouseEvent(&tme);

        m_bTracking = false;
    }
}

void CTipStatic::OnDestroy()
{
    // 首先禁止后续气泡操作
    m_bReady = false;

    // 停止定时器
    KillTimer(TIMER_HIDE_TIP);

    // 重置状态
    m_bTracking = false;
    m_bAutoShow = false;

    // 如果气泡窗口仍然存在，则主动销毁
    if (::IsWindow(m_toolTip.GetSafeHwnd()))
    {
        m_toolTip.DestroyWindow();
    }

    CStatic::OnDestroy();
}

bool CTipStatic::IsTipValid() const
{
    return m_bReady &&
        ::IsWindow(m_toolTip.GetSafeHwnd());
}

HBRUSH CTipStatic::CtlColor(CDC* pDC, UINT nCtlColor)
{
    if (!m_strTipText.IsEmpty())
    {
        // 存在警告，文字显示为红色
        pDC->SetTextColor(m_clrWarning);

        // 文字背景透明
        pDC->SetBkMode(TRANSPARENT);

        // 使用系统对话框背景画刷
        return ::GetSysColorBrush(COLOR_3DFACE);
    }

    // 正常状态，使用默认绘制方式
    return nullptr;
}

void CTipStatic::SetWarningColor(COLORREF clr)
{
    m_clrWarning = clr;

    if (::IsWindow(GetSafeHwnd()))
    {
        Invalidate();
    }
}
