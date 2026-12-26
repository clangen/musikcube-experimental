#include "list-view-model.h"
#include "list-view.h"
#include <algorithm>

namespace wtl {
    bool ListViewModel::Refresh(HWND list) const {
        const auto style = GetWindowLongPtrW(list, GWL_STYLE);
        const int count = Count();
        if ((style & (LVS_TYPEMASK | LVS_OWNERDATA)) != (LVS_REPORT | LVS_OWNERDATA) || count < 0) {
            return false;
        }
        return SendMessageW(list, LVM_SETITEMCOUNT, count, LVSICF_NOSCROLL) != FALSE;
    }

    LRESULT ListViewModel::Notify(NMHDR& notification, BOOL& handled) {
        handled = TRUE;
        switch (notification.code) {
            case LVN_GETDISPINFOW: {
                auto& item = reinterpret_cast<NMLVDISPINFOW&>(notification).item;
                if ((item.mask & LVIF_TEXT) && item.pszText && item.cchTextMax > 0) {
                    item.pszText[0] = L'\0';
                    if (item.iItem >= 0 && item.iItem < Count() && item.iSubItem >= 0) {
                        const auto text = Text(item.iItem, item.iSubItem);
                        const size_t length = std::min(text.size(), static_cast<size_t>(item.cchTextMax - 1));
                        text.copy(item.pszText, length);
                        item.pszText[length] = L'\0';
                    }
                }
                return 0;
            }
            case LVN_ODCACHEHINT: {
                const auto& hint = reinterpret_cast<NMLVCACHEHINT&>(notification);
                const int first = std::max(0, hint.iFrom);
                const int last = std::min(Count() - 1, hint.iTo);
                if (first <= last) {
                    Prefetch(first, last);
                }
                return 0;
            }
            case NM_CUSTOMDRAW:
                return Paint(reinterpret_cast<NMLVCUSTOMDRAW&>(notification));
            default:
                handled = FALSE;
                return 0;
        }
    }

    LRESULT ListViewModel::Paint(const NMLVCUSTOMDRAW& draw) const {
        const auto& item = draw.nmcd;
        if (item.dwDrawStage == CDDS_PREPAINT) {
            return ListView::BeginRowPaint(item.rc);
        }
        const bool after = item.dwDrawStage == CDDS_ITEMPOSTPAINT;
        if (!after && item.dwDrawStage != CDDS_ITEMPREPAINT) {
            return CDRF_DODEFAULT;
        }
        const int count = Count();
        if (count <= 0 || item.dwItemSpec >= static_cast<DWORD_PTR>(count)) {
            return CDRF_DODEFAULT;
        }

        const HWND list = item.hdr.hwndFrom;
        const int index = static_cast<int>(item.dwItemSpec);
        /* CDIS_SELECTED can also be set for unselected cells in themed lists. */
        const Row row { item.hdc, item.rc, index, ListView_GetItemState(list, index, LVIS_SELECTED) != 0 };
        if (!after) {
            const int saved = SaveDC(item.hdc);
            if (saved) {
                const bool painted = DrawRow(row);
                RestoreDC(item.hdc, saved);
                if (painted) {
                    return CDRF_SKIPDEFAULT;
                }
            }
            return this->columns.empty() ? CDRF_DODEFAULT : CDRF_NOTIFYPOSTPAINT;
        }

        /* LVIR_BOUNDS for column zero spans the whole row. the header gives
        the exact edges of every column, including after horizontal scrolling. */
        HWND header = ListView_GetHeader(list);
        for (int column : this->columns) {
            RECT bounds {};
            if (!header || !Header_GetItemRect(header, column, &bounds)) {
                continue;
            }
            MapWindowPoints(header, list, reinterpret_cast<POINT*>(&bounds), 2);
            bounds.top = item.rc.top;
            bounds.bottom = item.rc.bottom;
            if (IsRectEmpty(&bounds) || !RectVisible(item.hdc, &bounds)) {
                continue;
            }
            const int saved = SaveDC(item.hdc);
            if (saved) {
                IntersectClipRect(item.hdc, bounds.left, bounds.top, bounds.right, bounds.bottom);
                DrawCell(row, column, bounds);
                RestoreDC(item.hdc, saved);
            }
        }
        return CDRF_DODEFAULT;
    }
}
