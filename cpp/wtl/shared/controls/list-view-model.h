#pragma once
#include <windows.h>
#include <commctrl.h>
#include <initializer_list>
#include <string>
#include <vector>

namespace wtl {
    /* for a Unicode report control created with LVS_OWNERDATA. the host owns
    the model and forwards notifications for this list on its UI thread. */
    class ListViewModel {
    public:
        virtual ~ListViewModel() = default;

        virtual int Count() const = 0;
        virtual std::wstring Text(int row, int column) const = 0;

        /* call after creating the columns and whenever the data changes. */
        bool Refresh(HWND list) const;
        LRESULT Notify(NMHDR& notification, BOOL& handled);

    protected:
        struct Row {
            HDC dc;
            RECT bounds;
            int index;
            bool selected;
        };

        /* Windows draws the text and selection first in these columns.
        return empty text for cells that only need a graphic. */
        explicit ListViewModel(std::initializer_list<int> customColumns = {})
        : columns(customColumns) {}

        /* the inclusive hint is advisory. `Text()` and drawing must handle
        uncached rows without waiting for I/O. */
        virtual void Prefetch(int first, int last) {}

        /* return true to replace an entire row, including its cells. */
        virtual bool DrawRow(const Row&) const { return false; }

        /* draw over a native cell. column indices survive header reordering. */
        virtual void DrawCell(const Row&, int column, RECT cell) const {}

    private:
        LRESULT Paint(const NMLVCUSTOMDRAW& draw) const;

        std::vector<int> columns;
    };
}
