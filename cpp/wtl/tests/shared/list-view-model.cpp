#include "controls/list-view-model.h"
#undef NDEBUG
#include <cassert>

namespace {
    struct Model : wtl::ListViewModel {
        Model()
        : ListViewModel({ 0 }) {}

        int Count() const override { return this->count; }

        std::wstring Text(int row, int column) const override {
            assert(row == 3 && column == 1);
            return L"abcdef";
        }

        void Prefetch(int from, int to) override {
            this->first = from;
            this->last = to;
        }

        bool DrawRow(const Row& row) const override {
            SetBkMode(row.dc, TRANSPARENT);
            return row.index == 0;
        }

        void DrawCell(const Row& row, int column, RECT bounds) const override {
            assert(column == 0 && bounds.right - bounds.left == 72);
            assert(row.selected == (row.index == 1));
            RECT clip {};
            GetClipBox(row.dc, &clip);
            assert(EqualRect(&clip, &bounds));
            ++this->painted;
        }

        int count = 5;
        int first = -1;
        int last = -1;
        mutable int painted = 0;
    };
}

int main() {
    INITCOMMONCONTROLSEX controls { sizeof(controls), ICC_LISTVIEW_CLASSES };
    assert(InitCommonControlsEx(&controls));
    HWND host = CreateWindowW(L"STATIC", nullptr, WS_POPUP, 0, 0, 320, 240, nullptr, nullptr, nullptr, nullptr);
    HWND list = CreateWindowW(
        WC_LISTVIEWW, nullptr, WS_CHILD | LVS_REPORT | LVS_OWNERDATA, 0, 0, 320, 240, host, nullptr, nullptr, nullptr);
    assert(host && list);
    LVCOLUMNW column {};
    column.mask = LVCF_WIDTH;
    column.cx = 72;
    assert(ListView_InsertColumn(list, 0, &column) == 0);
    assert(ListView_InsertColumn(list, 1, &column) == 1);

    Model model;
    assert(!model.Refresh(host));
    assert(model.Refresh(list) && ListView_GetItemCount(list) == 5);
    BOOL handled = FALSE;
    NMLVDISPINFOW info {};
    info.hdr.code = LVN_GETDISPINFOW;
    wchar_t buffer[] = L"#####";
    info.item.mask = LVIF_TEXT;
    info.item.pszText = buffer;
    info.item.cchTextMax = 4;
    info.item.iItem = 3;
    info.item.iSubItem = 1;
    model.Notify(info.hdr, handled);
    assert(handled && std::wstring(buffer) == L"abc" && buffer[4] == L'#');

    /* an old display request or cache hint may arrive after the data shrinks. */
    model.count = 3;
    assert(model.Refresh(list) && ListView_GetItemCount(list) == 3);
    model.Notify(info.hdr, handled);
    assert(!buffer[0]);
    NMLVCACHEHINT hint {};
    hint.hdr.code = LVN_ODCACHEHINT;
    hint.iFrom = 1;
    hint.iTo = 4;
    model.Notify(hint.hdr, handled);
    assert(model.first == 1 && model.last == 2);

    NMLVCUSTOMDRAW draw {};
    auto& item = draw.nmcd;
    item.hdr.hwndFrom = list;
    item.hdr.code = NM_CUSTOMDRAW;
    item.dwDrawStage = CDDS_PREPAINT;
    assert(model.Notify(item.hdr, handled) == CDRF_DODEFAULT);
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = CreateBitmap(320, 240, 1, 1, nullptr);
    auto previous = SelectObject(dc, bitmap);
    item.hdc = dc;
    item.rc = { 0, 32, 144, 52 };
    assert(model.Notify(item.hdr, handled) & CDRF_NOTIFYITEMDRAW);
    item.dwDrawStage = CDDS_ITEMPREPAINT;
    assert(model.Notify(item.hdr, handled) == CDRF_SKIPDEFAULT);
    assert(GetBkMode(dc) == OPAQUE);
    ListView_SetItemState(list, 1, LVIS_SELECTED, LVIS_SELECTED);
    item.uItemState = CDIS_SELECTED;
    for (int index : { 1, 2 }) {
        item.dwItemSpec = index;
        item.dwDrawStage = CDDS_ITEMPREPAINT;
        assert(model.Notify(item.hdr, handled) == CDRF_NOTIFYPOSTPAINT);
        item.dwDrawStage = CDDS_ITEMPOSTPAINT;
        model.Notify(item.hdr, handled);
    }
    assert(model.painted == 2);
    item.hdr.code = NM_CLICK;
    model.Notify(item.hdr, handled);
    assert(!handled);
    SelectObject(dc, previous);
    DeleteObject(bitmap);
    DeleteDC(dc);
    DestroyWindow(host);
}
