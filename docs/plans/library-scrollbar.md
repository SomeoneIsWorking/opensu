---
id: 121
title: A scrollbar on the games list
status: done
created: 2026-12-01
---

# A scrollbar on the games list

Status: built 2026-12-03. A Flow grid shows a bar across the viewport just above the bottom bar,
the XMB one down the right edge and the Carousel one under its marker, the thumb at the eased
focus. A Paged grid has its page pill and no bar. Every list (`gpu2d::ui::ScrollView`) shows its bar whenever it
scrolls, not only with touch controls. Asked again 2026-12-02 (ROG Ally): no scrollbars and no
search button shown ([issue](../issues/home-no-scrollbars-no-search-button.md)).

Asked by the player (2026-12-01, Mac):

> Also games list needs a scrollbar

Said 2026-12-03, after the bar showed on a Paged Home:

> scrollbar isn't needed in pages layout obviously

2026-12-03: the scrollbar not being interactive may be fine; it was meant only to show
the length of the wall. The bar is a mark of length only; it takes no drag or click.
