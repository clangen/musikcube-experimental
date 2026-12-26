#pragma once

#include "child-layout.h"
#include "dock-tree.h"
#include "docking.h"
#include "controls/splitter.h"
#include <array>

namespace wtl {
    /* one native grip per possible split. the tree owns the sizes and
    the docking controller handles capture and the live resize preview. */
    template<class Tree> class DockSplitters {
    public:
        DockSplitters(Tree& tree, Docking& docking)
        : tree(tree)
        , docking(docking) {}

        void SetStyle(Splitter::Style style) {
            for (auto& divider : this->dividers) {
                divider.grip.SetStyle(style);
            }
        }

        bool Create(HWND parent, const wchar_t* name, std::function<void()> arrange) {
            if (!arrange) {
                return false;
            }

            auto drag = [this, parent, arrange](POINT point) {
                this->docking.BeginResize(parent, point, this->tree, arrange);
            };
            for (auto& divider : this->dividers) {
                auto step = [this, parent, arrange, &divider](int pixels) {
                    const int delta = DisplayScale::For(parent).Logical(pixels);
                    if (this->tree.ResizeAt(divider.center, { delta, delta })) {
                        arrange();
                    }
                };
                if (!divider.grip.CreateGrip(parent, name, drag, step)) {
                    return false;
                }
            }
            return true;
        }

        /* call after arranging the tree. the same grip can divide
        columns on one pass and rows on the next. */
        void Arrange(ChildLayout& batch) {
            const auto scale = DisplayScale::For(batch.Parent());
            size_t index = 0;
            this->tree.ForEachSplitter([&](RECT gap, ResizeAxis axis) {
                auto& divider = this->dividers[index++];
                divider.center = { (gap.left + gap.right) / 2, (gap.top + gap.bottom) / 2 };
                divider.grip.SetDirection(
                    axis == ResizeAxis::Horizontal ? Splitter::Direction::Columns : Splitter::Direction::Rows);

                const int x = scale.Pixels(gap.left);
                const int y = scale.Pixels(gap.top);
                batch.Place(
                    divider.grip.Window(), x, y, scale.Pixels(gap.right) - x, scale.Pixels(gap.bottom) - y, true);
            });

            while (index < this->dividers.size()) {
                batch.Place(this->dividers[index++].grip.Window(), 0, 0, 0, 0, false);
            }
        }

    private:
        struct Divider {
            Splitter grip;
            POINT center {};
        };

        Tree& tree;
        Docking& docking;
        std::array<Divider, Tree::MaxSplitters> dividers;
    };
}
