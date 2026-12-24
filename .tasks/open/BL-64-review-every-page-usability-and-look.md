---
id: BL-64
title: "Review every page: usability, look and feel"
type: task
status: open
priority: medium
---

# BL-64 Review every page: usability, look and feel

The owner, 2026-12-24: the app has grown (the characters, for example, may take a lot of space); time to go through all of its
pages, check their usability and look, and improve them. Before BL-52 step 4 (agreed 2026-12-24).

- **First a review, no code:** every page and dialog from its screenshots (`run-chess-app` skill, `scenes.md`), light and dark,
  at the usual window size and a small one. What is written down for each: what takes more space than it is worth, what is hard to find,
  too many choices at once, text that is too long, what differs from the other pages.
- **To look at first:** the vs-computer setup (levels, characters, engine, side, clock, Chess960 in one dialog); then Home,
  the game page, Settings (the Engines and Computer parts), Games, Online.
- The findings, ranked, with a proposal each, go into `docs/BL-64-UiReviewPlan.md` for the owner to choose from; then one PR
  per page or per group of small ones.
- Related: BL-02 (app modernisation), BL-13 (the game page on wide screens). BL-52 step 4 adds a setup with two robots: it
  uses the vs-computer dialog's choice, so what is found there matters to it too.
