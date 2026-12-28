#include "pch.h"
#include "WeatherPro.h"
#include "MainItem.h"
#include "DataManager.h"
#include "MainSettingsDlg.h"
#include "resource.h"
#include "Common.h"

#include <memory>
#include <optional>

namespace 
{
    int CalcPixelSize(int dpi, int pixel_size) {
        return dpi * pixel_size / 96;
    }

    constexpr int TS_GAP_PIXELS{ 10 };             // pixels between the end and the beginning when scrolling
    constexpr int TS_PIXELS_PER_SECOND{ 30 };      // pixels scrolled per second
    constexpr DWORD TS_INITIAL_PAUSE_MS{ 1000 };   // pause duration (in milliseconds) before each round of scrolling begins
    constexpr DWORD TS_STOP_PAUSE_MS{ 2000 };      // pause duration (in milliseconds) after each round of scrolling end
    constexpr int TS_LOOPS_BEFORE_STOP{ 2 };       // number loops of each round of scrolling

    class ScrollableText
    {
    public:
        void SetText(const CString &text) {
            if (scrolling_state_.text == text)
                return;

            scrolling_state_.text = text;

            scrolling_state_.text_width = 0;
            scrolling_state_.text_height = 0;

            scrolling_state_.need_scroll = false;
            scrolling_state_.metrics_valid = false;

            scrolling_state_.last_draw_size = CSize(0, 0);
            scrolling_state_.start_tick = ::GetTickCount64();
        }

        void Draw(IPluginDrawer &drawer, const CRect &rc, bool text_align_right) {
            if (scrolling_state_.text.IsEmpty() || rc.IsRectEmpty())
                return;

            auto text_alignment = text_align_right ? 
                IPluginDrawer::Alignment::RIGHT : IPluginDrawer::Alignment::LEFT;

            UpdateMetrics(drawer, rc);

            const CString text = scrolling_state_.text;
            const int text_width = scrolling_state_.text_width;
            const int text_height = scrolling_state_.text_height;
            const bool need_scroll = scrolling_state_.need_scroll;


            const int text_y = rc.top + (rc.Height() - text_height) / 2;

            if (!need_scroll) {
                drawer.DrawWindowText(rc.left, text_y, rc.Width(), rc.Height(),
                                      text, RGB(0, 255, 128), text_alignment);
                return;
            }

            // Note: As of commit 930f175, the IPluginDrawer in v8 plugin interface 
            //       cannot undo the drawing clip region, so after using 
            //       SetDrawRect, all subsequent display items will be affected.
            drawer.SetDrawRect(rc.left, rc.top, rc.Width(), rc.Height());

            const int offset_x = CalcOffset();
            //const int text_x = rc.left - offset_x;
            const int base_x = rc.right - text_width;
            const int text_x = base_x - offset_x;

            drawer.DrawWindowText(text_x, text_y, text_width, text_height,
                                  text, RGB(128, 255, 128));

            drawer.DrawWindowText(text_x + text_width + TS_GAP_PIXELS,
                                  text_y,
                                  text_width,
                                  text_height,
                                  text,
                                  RGB(128, 0, 128));
        }

    private:
        struct TextScrollingState
        {
            CString text;

            int text_width = 0;
            int text_height = 0;

            CSize last_draw_size{ 0, 0 };
            QWORD start_tick = 0;

            bool need_scroll = false;
            bool metrics_valid = false;
        };

        [[nodiscard]]
        int CalcOffset() const {
            if (!scrolling_state_.need_scroll)
                return 0;

            const int reset_width =
                scrolling_state_.text_width + TS_GAP_PIXELS;

            if (reset_width <= 0)
                return 0;

            const auto now = ::GetTickCount64();
            const auto elapsed = now - scrolling_state_.start_tick;

            const auto one_loop_ms = static_cast<QWORD>(
                static_cast<long long>(reset_width) * 1000 / TS_PIXELS_PER_SECOND
                );

            const auto moving_phase_ms = one_loop_ms * TS_LOOPS_BEFORE_STOP;

            const auto total_cycle_ms = TS_INITIAL_PAUSE_MS + moving_phase_ms + TS_STOP_PAUSE_MS;

            if (total_cycle_ms == 0)
                return 0;

            const auto cycle_elapsed = elapsed % total_cycle_ms;

            // 每个大周期开始时，先完整显示一会儿
            if (cycle_elapsed < TS_INITIAL_PAUSE_MS)
                return 0;

            const auto moving_elapsed =
                cycle_elapsed - TS_INITIAL_PAUSE_MS;

            // 滚动 N 圈结束后，停在初始位置几秒
            if (moving_elapsed >= moving_phase_ms)
                return 0;

            int offset = static_cast<int>(
                static_cast<long long>(moving_elapsed) * TS_PIXELS_PER_SECOND / 1000
                );

            offset %= reset_width;

            return offset;
        }

        void UpdateMetrics(IPluginDrawer &drawer, const CRect &rc) {
            const CSize draw_size = rc.Size();

            if (scrolling_state_.metrics_valid &&
                scrolling_state_.last_draw_size == draw_size)
            {
                return;
            }

            drawer.GetTextExtent(scrolling_state_.text,
                                 scrolling_state_.text_width,
                                 scrolling_state_.text_height);

            scrolling_state_.need_scroll = scrolling_state_.text_width > rc.Width();

            scrolling_state_.last_draw_size = draw_size;
            scrolling_state_.metrics_valid = true;

            scrolling_state_.start_tick = ::GetTickCount64();
        }

        TextScrollingState scrolling_state_;
    };

    enum class IconKind {
        None,
        Loading,
        Weather
    };

    struct IconModel {
        IconKind kind{ IconKind::None };
        int weather_icon_index{ 0 };
    };

    struct TextModel {
        CString line1;
        CString line2;
        bool scroll{ false };
    };

    struct RenderModel {
        TextModel text;
        IconModel icon;
        bool draw_notification_dot{ false };
    };

    struct LayoutResult {
        bool dual_line{ false };

        std::optional<CRect> icon_rect;
        std::array<CRect, 2> text_rects;
    };

    RenderModel BuildRenderModel(bool is_updating, bool dual_line,
                                 const DataManager::Snapshot* data_snapshot,
                                 const WeatherApi& api,
                                 const DataManager::Config& cfg) {
        RenderModel model;

        if (is_updating) {
            model.text.line1 = dual_line ? CString{} : cmn::GetStringRes(IDS_UPDATING);
            model.text.line2 = dual_line ? cmn::GetStringRes(IDS_UPDATING) : CString{};

            if (cfg.draw_weather_icon) {
                model.icon.kind = IconKind::Loading;
            }

            return model;
        }

        const auto weather_txt = data_snapshot->GetWeatherItem(cfg.time_slot, WeatherItem::WEATHER_TEXT);
        const auto temperature = data_snapshot->GetWeatherItem(cfg.time_slot, WeatherItem::TEMPERATURE);
        
        if (dual_line) {
            if (!cfg.draw_weather_icon && weather_txt.empty() && temperature.empty()) {
                model.text.line2 = cmn::GetStringRes(IDS_NO_DATA);
            } else {
                model.text.line1 = weather_txt.data();
                model.text.line2 = temperature.data();
            }
        } else {

            if (cfg.draw_weather_icon) {
                model.text.line1 = temperature.data();
            } else {
                if (weather_txt.empty() && temperature.empty()) {
                    model.text.line1 = cmn::GetStringRes(IDS_NO_DATA);
                } else {
                    model.text.line1 = std::format(L"{} {}", weather_txt, temperature).c_str();
                }
            }
        }

        if (cfg.draw_weather_icon) {
            if (const auto *weather_icons = api.GetWeatherIcons();
                weather_icons != nullptr) {
                const auto weather_code{
                    data_snapshot->GetWeatherItem(cfg.time_slot, WeatherItem::WEATHER_CODE)
                };

                model.icon.kind = IconKind::Weather;
                model.icon.weather_icon_index = api.GetWeatherIconIndex(weather_code);
            }
        }

        model.draw_notification_dot =
            cfg.draw_weather_icon && 
                cfg.draw_alerts_notification_dot &&
                    !data_snapshot->GetWeatherItem(WeatherTimeSlot::REALTIME, WeatherItem::ALERTS).empty();

        // preview: disable scollable text
        //model.text.scroll = cfg.main_item_scroll_text;
        model.text.scroll = false;

        return model;
    }

    LayoutResult BuildLayout(int x, int y, int w, int h, bool dual_line, bool has_icon, int taskbar_wnd_dpi) {
        LayoutResult layout;
        layout.dual_line = dual_line;

        const auto icon_text_gap = CalcPixelSize(taskbar_wnd_dpi, 4);
        const auto pixel_size_16 = CalcPixelSize(taskbar_wnd_dpi, 16);
        const auto pixel_size_32 = CalcPixelSize(taskbar_wnd_dpi, 32);

        int text_left = x;

        if (has_icon) {
            const auto icon_size = dual_line ? pixel_size_32 : pixel_size_16;
            const auto icon_y = y + std::max(0, h - icon_size) / 2;

            CRect rc_icon{
                x,
                icon_y,
                x + icon_size,
                icon_y + icon_size
            };

            layout.icon_rect = rc_icon;
            text_left = rc_icon.right + icon_text_gap;
        }

        if (dual_line) {
            const auto text_y_offset = h / 2 - pixel_size_16;

            CRect rc_line1{
                text_left,
                y + text_y_offset,
                x + w,
                y + text_y_offset + pixel_size_16
            };

            CRect rc_line2{
                text_left,
                rc_line1.bottom + 1,
                x + w,
                rc_line1.bottom + pixel_size_16 + 1
            };

            layout.text_rects[0] = rc_line1;
            layout.text_rects[1] = rc_line2;
        } else {
            CRect rc_text{
                text_left,
                y,
                x + w,
                y + h
            };

            layout.text_rects[0] = rc_text;
        }

        return layout;
    }

    void DrawIcon(IPluginDrawer &drawer, const CRect &icon_rc, const IconModel &icon_model, const WeatherApi &api) {
        static int loading_frame_idx{ 0 };

        switch (icon_model.kind) {
            case IconKind::None:
                return;

            case IconKind::Loading: {
                const auto *icon_res = IconManager::Instance().GetIconSheet(IconResType::Loading);
                if (icon_res == nullptr) {
                    return;
                }

                icon_res->Draw(drawer, icon_rc, loading_frame_idx);
                loading_frame_idx = (loading_frame_idx + 1) % icon_res->GetMaxCount();
                return;
            }

            case IconKind::Weather: {
                const auto* icon_res = api.GetWeatherIcons();
                if (icon_res == nullptr) {
                    return;
                }

                icon_res->Draw(drawer, icon_rc, icon_model.weather_icon_index);
                return;
            }
        }
    }

    ScrollableText scrollable_text_line1, scrollable_text_line2;

    void DrawItemText(IPluginDrawer &drawer, const TextModel& text, const LayoutResult& layout,
                      bool text_align_right, unsigned long color) {
        auto text_alignment = text_align_right ? IPluginDrawer::Alignment::RIGHT : IPluginDrawer::Alignment::LEFT;

        if (layout.dual_line) {
            CRect rc_line1 = layout.text_rects[0];
            CRect rc_line2 = layout.text_rects[1];

            if (text.scroll) {
                scrollable_text_line1.SetText(text.line1);
                scrollable_text_line1.Draw(drawer, rc_line1, text_align_right);

                scrollable_text_line2.SetText(text.line2);
                scrollable_text_line2.Draw(drawer, rc_line2, text_align_right);
            } else {
                drawer.DrawWindowText(rc_line1.left, rc_line1.top, rc_line1.Width(), rc_line1.Height(),
                                        text.line1, color, text_alignment);
                drawer.DrawWindowText(rc_line2.left, rc_line2.top, rc_line2.Width(), rc_line2.Height(),
                                        text.line2, color, text_alignment);
            }
        } else {
            CRect rc_text = layout.text_rects[0];

            if (text.scroll) {
                scrollable_text_line1.SetText(text.line1);
                scrollable_text_line1.Draw(drawer, rc_text, text_align_right);

                scrollable_text_line2.SetText(CString{});
            } else {
                drawer.DrawWindowText(rc_text.left, rc_text.top, rc_text.Width(), rc_text.Height(),
                                      text.line1, color, text_alignment);
            }
        }
    }

    // draw a red dot on icon upper-right corner
    void DrawNotificationDot(IPluginDrawer &drawer, const CRect &icon_rc) {
        const auto icon_notify_dot = IconManager::Instance().GetIcon(IDI_ICON_NOTIFY_DOT);
        if (icon_notify_dot == nullptr) {
            return;
        }

        const auto icon_size = std::min(icon_rc.Height(), icon_rc.Width());
        const auto dot_size = icon_size / 3;

        drawer.DrawIcon(icon_notify_dot,
                        icon_rc.right - dot_size,
                        icon_rc.top,
                        icon_rc.right,
                        icon_rc.top + dot_size);
    }
}

const wchar_t* MainItem::GetItemName() const {
    return L"WeatherPro";
}

const wchar_t* MainItem::GetItemId() const {
    return L"QvgpuGO5";
}

const wchar_t* MainItem::GetItemLableText() const
{
    return L"";
}

const wchar_t* MainItem::GetItemValueText() const
{
    return L"";
}

const wchar_t* MainItem::GetItemValueSampleText() const {
    return L"";
}

bool MainItem::IsCustomDraw() const {
    return true;
}

int MainItem::GetItemWidth() const {
    return dual_line_mode ? 80 : 60;
}

int MainItem::GetItemWidthEx(void* hDC) const {
    //if (const auto &cfg = DataManager::Instance().GetConfig();
    //    !cfg.main_item_scroll_text) {
    //    return real_width;
    //}
    //
    //auto max_width = CalcPixelSize(taskbar_wnd_dpi, GetItemWidth());
    //return std::min(max_width, real_width);

    // preview: scrollable text is disabled, return real width directly
    return real_width;
}

bool MainItem::DrawItemEx(IPluginDrawer *pDrawer, int x, int y, int w, int h, bool dark_mode) {
    if (pDrawer == nullptr || w <= 0 || h <= 0) {
        return false;
    }

    auto *ptr_dc = CDC::FromHandle(static_cast<HDC>(pDrawer->GetHDC()));
    if (ptr_dc == nullptr) {
        return false;
    }

    const auto is_updating = DataManager::IsUpdating();
    const auto data_snapshot = DataManager::GetSnapshot();

    if (!is_updating && data_snapshot == nullptr) {
        return true;
    }

    const auto item_value_color = WeatherPro::Instance().item_value_color;

    const auto &api = DataManager::Instance().GetApi();
    const auto &cfg = DataManager::Instance().GetConfig();

    const auto pixel_size_32 = CalcPixelSize(taskbar_wnd_dpi, 32);

    dual_line_mode = cfg.enable_dual_line_mode && h >= pixel_size_32;

    const auto *snapshot_ptr = data_snapshot.get();
    auto model = BuildRenderModel(is_updating, dual_line_mode, snapshot_ptr, api, cfg);

    const bool has_icon = model.icon.kind != IconKind::None;
    auto layout = BuildLayout(x, y, w, h, dual_line_mode, has_icon, taskbar_wnd_dpi);

    int line1_w{ 0 }, line1_h{ 0 }, line2_w{ 0 }, line2_h{ 0 };
    pDrawer->GetTextExtent(model.text.line1, line1_w, line1_h);
    pDrawer->GetTextExtent(model.text.line2, line2_w, line2_h);
    real_width = std::max(line1_w, line2_w);

    if (layout.icon_rect.has_value()) {
        DrawIcon(*pDrawer, *layout.icon_rect, model.icon, api);

        if (model.draw_notification_dot) {
            DrawNotificationDot(*pDrawer, *layout.icon_rect);
        }

        real_width += layout.text_rects[0].left - layout.icon_rect.value().left;
    }

    DrawItemText(*pDrawer, model.text, layout, text_align_right, item_value_color);

    return true;
}

int MainItem::OnMouseEvent(MouseEventType type, int x, int y, void* hWnd, int flag) {
    AFX_MANAGE_STATE(AfxGetStaticModuleState())

    if (type == MouseEventType::MT_DBCLICKED) {
        const auto &cfg = DataManager::Instance().GetConfig();

        if (cfg.double_click_action == DataManager::LDoubleClickAction::OpenSettingWindow) {
            WeatherPro::Instance().ShowOptionsDialog(hWnd);
        } else {
            WeatherPro::Instance().UpdateWeather(true);
        }

        return 1;
    }

    return 0;
}

int MainItem::IsDoubleLineExclusive() const {
    return DataManager::Instance().GetConfig().enable_dual_line_mode;
}
