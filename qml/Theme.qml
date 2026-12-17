// SPDX-License-Identifier: GPL-3.0-or-later
pragma Singleton

import QtQuick

// Design tokens: one-to-one mirror of docs/design/tokens.css (v1).
// Naming: --color-bg-base -> colorBgBase, --space-4 -> space4. Translucent colors use #AARRGGBB.
// Rule: QML files take every color, size and duration from here; no magic values elsewhere.
QtObject {
    id: theme

    // ------------------------------------------------------------------ Color: background
    readonly property color colorBgBase: "#0B0D12"
    readonly property color colorBgSurface: "#151922"
    readonly property color colorBgSurface2: "#1D222D"
    readonly property color colorBgSurface3: "#272D3A"
    readonly property color colorBgPlayer: "#000000"

    readonly property color colorBorder: "#2E3442"
    readonly property color colorBorderStrong: "#454D5E"

    // ------------------------------------------------------------------ Color: text
    readonly property color colorTextPrimary: "#F1F2F4"
    readonly property color colorTextSecondary: "#AEB5C2"
    readonly property color colorTextTertiary: "#969EAE"
    readonly property color colorTextOnAccent: "#1A1206"

    // ------------------------------------------------------------------ Color: accent ("lamp amber")
    readonly property color colorAccent: "#F4B860"
    readonly property color colorAccentHover: "#FFCB85"
    readonly property color colorAccentPressed: "#DDA04A"
    readonly property color colorAccentSubtle: "#24F4B860"

    // ------------------------------------------------------------------ Color: status
    readonly property color colorSuccess: "#5FD08F"
    readonly property color colorDanger: "#FF7A6E"
    readonly property color colorDangerSubtle: "#24FF7A6E"
    readonly property color colorInfo: "#8FB1E8"
    readonly property color colorInfoSubtle: "#248FB1E8"
    readonly property color colorOffline: "#A3ACBD"
    readonly property color colorOfflineBg: "#2A303C"

    // ------------------------------------------------------------------ Color: flat translucent layers
    readonly property color colorScrimModal: "#B8050609"
    readonly property color colorOfflineVeil: "#9E0B0D12"
    readonly property color colorPlayerChrome: "#8C000000"
    readonly property color colorOsdBg: "#DB101218"
    readonly property color colorTopbarSolid: "#F50B0D12"

    // ------------------------------------------------------------------ Backdrop scrims (linear gradients)
    // Use as `Rectangle { gradient: Theme.scrimLeft }`. QML gradient position 0 is the left/top edge, so the
    // CSS "0deg" (bottom-to-top) gradients are mirrored: their 0% stop sits at position 1.
    // --scrim-left: 90deg, #0B0D12 0%, 0.92 28%, 0.55 55%, 0 80%
    readonly property Gradient scrimLeft: Gradient {
        orientation: Gradient.Horizontal
        GradientStop {
            position: 0.0
            color: "#FF0B0D12"
        }
        GradientStop {
            position: 0.28
            color: "#EB0B0D12"
        }
        GradientStop {
            position: 0.55
            color: "#8C0B0D12"
        }
        GradientStop {
            position: 0.80
            color: "#000B0D12"
        }
    }
    // --scrim-bottom: 0deg, #0B0D12 0%, 0.75 22%, 0 55% (measured from the bottom edge)
    readonly property Gradient scrimBottom: Gradient {
        orientation: Gradient.Vertical
        GradientStop {
            position: 0.45
            color: "#000B0D12"
        }
        GradientStop {
            position: 0.78
            color: "#BF0B0D12"
        }
        GradientStop {
            position: 1.0
            color: "#FF0B0D12"
        }
    }
    // --scrim-player-top: 180deg, black 0.70 -> 0
    readonly property Gradient scrimPlayerTop: Gradient {
        orientation: Gradient.Vertical
        GradientStop {
            position: 0.0
            color: "#B3000000"
        }
        GradientStop {
            position: 1.0
            color: "#00000000"
        }
    }
    // --scrim-player-bottom: 0deg, black 0.80 -> 0 (measured from the bottom edge)
    readonly property Gradient scrimPlayerBottom: Gradient {
        orientation: Gradient.Vertical
        GradientStop {
            position: 0.0
            color: "#00000000"
        }
        GradientStop {
            position: 1.0
            color: "#CC000000"
        }
    }

    // ------------------------------------------------------------------ Typography
    // Families are taken from the system (not embedded); fontconfig falls back further if needed.
    readonly property string fontFamilyUi: "Ubuntu Sans"
    readonly property string fontFamilyUiFallback: "Noto Sans"
    readonly property string fontFamilyMono: "Ubuntu Sans Mono"
    readonly property string fontFamilyMonoFallback: "Ubuntu Mono"

    readonly property int fontWeightRegular: Font.Normal
    readonly property int fontWeightMedium: Font.Medium
    readonly property int fontWeightSemibold: Font.DemiBold
    readonly property int fontWeightBold: Font.Bold
    readonly property int fontWeightBlack: Font.ExtraBold

    // size / line height (px). Badges never use capitalization (Turkish İ/ı).
    readonly property int typeHeroSize: 56
    readonly property int typeHeroLine: 60
    readonly property int typeHeroSizeSm: 40
    readonly property int typeHeroLineSm: 44
    readonly property int typeH1Size: 32
    readonly property int typeH1Line: 40
    readonly property int typeH2Size: 22
    readonly property int typeH2Line: 28
    readonly property int typeH3Size: 17
    readonly property int typeH3Line: 24
    readonly property int typeBodySize: 15
    readonly property int typeBodyLine: 22
    readonly property int typeLabelSize: 14
    readonly property int typeLabelLine: 20
    readonly property int typeCaptionSize: 13
    readonly property int typeCaptionLine: 18
    readonly property int typeBadgeSize: 11
    readonly property int typeBadgeLine: 16
    readonly property int typeOsdSize: 22
    readonly property int typeOsdLine: 28
    readonly property int typeSubtitleSize: 40
    readonly property real letterSpacingTight: -0.5

    // ------------------------------------------------------------------ Spacing (4 px base)
    readonly property int space0: 0
    readonly property int space1: 4
    readonly property int space2: 8
    readonly property int space3: 12
    readonly property int space4: 16
    readonly property int space5: 20
    readonly property int space6: 24
    readonly property int space8: 32
    readonly property int space10: 40
    readonly property int space12: 48
    readonly property int space16: 64

    // Page gutter: window width < 1440 -> Sm, otherwise Lg.
    readonly property int pageGutterSm: 32
    readonly property int pageGutterLg: 56

    // ------------------------------------------------------------------ Sizes
    readonly property int topbarHeight: 64
    readonly property int bannerHeight: 44
    readonly property int posterWidthSm: 148
    readonly property int posterWidthLg: 184
    readonly property real posterRatio: 1.5
    readonly property int posterGap: 16
    readonly property int landscapeCardWidth: 300
    readonly property int episodeThumbWidth: 208
    readonly property int controlHeight: 40
    readonly property int controlHeightSm: 32
    readonly property int iconButtonSize: 40
    readonly property int playerIconButtonSize: 44
    readonly property int dialogWidth: 480
    readonly property int dialogWidthLg: 720
    readonly property int sidePanelWidth: 400
    readonly property int settingsNavWidth: 220
    readonly property int windowMinWidth: 1024
    readonly property int windowMinHeight: 640

    // ------------------------------------------------------------------ Corner radius
    readonly property int radiusXs: 4
    readonly property int radiusSm: 6
    readonly property int radiusMd: 10
    readonly property int radiusLg: 14
    // Pills: prefer height / 2 in QML; this value mirrors the CSS token.
    readonly property int radiusPill: 999

    // ------------------------------------------------------------------ Shadow (MultiEffect, single layer)
    // --shadow-1: 0 2px 8px rgba(0,0,0,0.40), hovered poster
    readonly property color shadow1Color: "#66000000"
    readonly property real shadow1Blur: 0.3
    readonly property int shadow1VerticalOffset: 2
    // --shadow-2: 0 12px 32px rgba(0,0,0,0.55), menu / dialog / panel
    readonly property color shadow2Color: "#8C000000"
    readonly property real shadow2Blur: 0.8
    readonly property int shadow2VerticalOffset: 12

    // ------------------------------------------------------------------ Focus
    readonly property int focusRingWidth: 2
    readonly property int focusRingOffset: 2
    readonly property color focusRingColor: colorAccent

    // ------------------------------------------------------------------ Motion (ms)
    readonly property int motionFast: 120
    readonly property int motionBase: 200
    readonly property int motionSlow: 320
    readonly property int motionSkeleton: 1200
    readonly property int easeOut: Easing.OutCubic
    readonly property int easeInOut: Easing.InOutCubic
    readonly property real posterHoverScale: 1.05
    readonly property int controlsHideDelay: 3000
    readonly property int osdDuration: 1500

    // ------------------------------------------------------------------ Component values (T-008, proto.css values)
    readonly property int compactBreakpoint: 1440
    readonly property color colorHoverOverlay: "#14FFFFFF"
    readonly property color colorNavHover: "#0FFFFFFF"
    readonly property color colorControlSecondary: "#E0272D3A"
    readonly property color colorControlSecondaryHover: "#333A4A"
    readonly property color colorDangerBorder: "#66FF7A6E"
    readonly property color colorDangerHover: "#38FF7A6E"
    readonly property color colorToastErrorBorder: "#73FF7A6E"
    readonly property color colorSuccessSubtle: "#295FD08F"
    readonly property color colorProgressTrack: "#2EFFFFFF"
    readonly property color colorSearchBg: "#D91D222D"
    readonly property color colorTopbarFade: "#D90B0D12"
    readonly property int borderWidth: 1
    readonly property real opacityDisabled: 0.4
    readonly property real pressScale: 0.97
    readonly property real skeletonOpacityMin: 0.5
    readonly property int controlHeightLg: 48
    readonly property int buttonPaddingSm: 14
    readonly property int buttonPaddingMd: 20
    readonly property int buttonPaddingLg: 28
    readonly property int typeButtonLgSize: 16
    readonly property int iconSizeXs: 12
    readonly property int iconSizeSm: 16
    readonly property int iconSizeMd: 20
    readonly property int iconSizeLg: 24
    readonly property int iconSizeXl: 48
    readonly property int iconButtonSizeSm: 32
    readonly property int badgeHeight: 20
    readonly property int countBadgePadding: 6
    readonly property int navItemHeight: 36
    readonly property int navIndicatorHeight: 2
    readonly property int searchWidth: 240
    readonly property int searchWidthSm: 200
    readonly property int searchHeight: 36
    readonly property int wordmarkSize: 20
    readonly property int wordmarkMarkSize: 26
    readonly property int wordmarkMarkStroke: 3
    readonly property int wordmarkMarkInset: 5
    readonly property real letterSpacingWordmark: -0.3
    readonly property int topbarSolidThreshold: 24
    readonly property int toastMaxWidth: 520
    readonly property int toastBottomOffset: 32
    readonly property int toastDuration: 5000
    readonly property int tooltipDelay: 600
    readonly property int spinnerSize: 16
    readonly property int spinnerSizeLg: 32
    readonly property int spinnerStroke: 2
    readonly property int spinnerStrokeLg: 3
    readonly property int motionSpinner: 900
    readonly property int progressHeight: 4
    readonly property int dialogIconSize: 48

    // Transparent top bar (proto.css .topbar): colorTopbarFade at the top -> transparent at the bottom.
    readonly property Gradient topbarFade: Gradient {
        orientation: Gradient.Vertical
        GradientStop {
            position: 0.0
            color: theme.colorTopbarFade
        }
        GradientStop {
            position: 1.0
            color: Qt.rgba(theme.colorTopbarFade.r, theme.colorTopbarFade.g, theme.colorTopbarFade.b, 0)
        }
    }

    // ------------------------------------------------------------------ QML-only (no CSS token; prototype values)
    // Player seek bar (s06-player .seek): 20 px hit area, 4 px track (white 25 %), 14 px knob.
    readonly property int seekBarHeight: 20
    readonly property int seekTrackHeight: 4
    readonly property int seekKnobSize: 14
    readonly property color colorSeekTrack: "#40FFFFFF"
    // Player bottom bar: scrim starts this far above the controls (.p-bottom padding-top 60 px).
    readonly property int playerBarScrimHeight: 60
    // Player (proto.css .p-top, .p-btn, .time, .vol, .ab-*, .hover-time, .chip, .persist, .osd, .p-menu, .side-panel,
    // .track-item, .stepper, .center-msg): controls hide after 3 s without pointer movement.
    readonly property int playerHideDelay: 3000
    readonly property int playerWindowWidth: 1280 // player-only window (T-052)
    readonly property int playerWindowHeight: 720
    readonly property int playerTopScrimHeight: 120
    readonly property int playerSidePadding: 24
    readonly property int playerControlGap: 6
    readonly property int playerIconSize: 24
    readonly property int playerPlayIconSize: 28
    readonly property int playerVolumeWidth: 88
    readonly property int playerVolumeMinRoom: 640 // narrower control rows (side panel at 1024 px) drop the slider
    readonly property int seekTrackHoverHeight: 6
    readonly property int seekPreviewInterval: 150 // ms between jumps while the knob is dragged
    readonly property int seekTipGap: 22
    readonly property int abMarkGap: 12
    readonly property int abMarkRadius: 3
    readonly property int abRangeOverhang: 2
    readonly property color colorAbRange: "#598FB1E8"
    readonly property color colorTextOnInfo: "#0B1730"
    readonly property int chipHeight: 28
    readonly property int chipPadding: 10
    readonly property color colorChipAccentBorder: "#80F4B860"
    readonly property color colorChipInfoBorder: "#808FB1E8"
    readonly property int chipsTop: 24
    readonly property int chipsTopBelowBar: 76
    // "Up next" card (proto.css .next-card).
    readonly property int nextCardWidth: 380
    readonly property int nextCardBottom: 120
    readonly property int nextCardSide: 32
    readonly property int nextCardGap: 14
    readonly property int nextCardThumbWidth: 128
    readonly property int osdPaddingX: 20
    readonly property int osdPaddingY: 12
    readonly property int subtitleLift: 72 // subtitles above the visible controls
    readonly property int playerMenuWidth: 240
    readonly property int playerMenuGap: 8
    readonly property color colorPlayerBorder: "#1FFFFFFF"
    readonly property color colorPlayerPanel: "#F0101218"
    readonly property int trackItemHeight: 40
    readonly property int trackItemPadding: 10
    readonly property int panelTabHeight: 40
    readonly property int panelSectionGap: 18
    readonly property int delayInputWidth: 84
    readonly property color colorDropScrim: "#99000000"
    readonly property int messageIconCircle: 64
    readonly property int messageMaxWidth: 560
    // Settings (s08-settings .s-main, .row-icon, .status::before, .kv): content column, list row icon tile, status dot.
    readonly property int settingsContentMaxWidth: 900
    readonly property int listRowIconSize: 40
    // Unmatched page (s07-unmatched; proto.css .row): page at most 1200 px wide, lead 720 px, rows padded 14 px.
    readonly property int unmatchedMaxWidth: 1200
    readonly property int unmatchedLeadMaxWidth: 720
    readonly property int unmatchedRowPadding: 14
    // "Fix match" dialog (s07-unmatched .fix-form, .results, .res-row; the year is 116 instead of 96 px wide, "İsteğe bağlı" does not fit otherwise): the results are 340 px high, less in a low
    // window (the rest of the dialog and its margins take fixDialogChrome).
    readonly property int fixYearWidth: 116
    readonly property int fixResultsHeight: 340
    readonly property int fixResultsMinHeight: 120
    readonly property int fixDialogChrome: 400
    readonly property int fixRowPadding: 10
    readonly property int fixPosterWidth: 56
    readonly property int fixPosterHeight: 84
    readonly property int segmentPadding: 3
    readonly property color colorListRowHover: "#191D27"
    readonly property int statusDotSize: 8
    readonly property int settingsDetailLabelWidth: 160
    // Settings > About: wordmark, TMDB logo.
    readonly property int aboutWordmarkSize: 28
    readonly property int aboutMarkSize: 36
    readonly property int tmdbLogoHeight: 36
    // Settings navigation (proto.css .s-nav a): 40 px items, 10 px icon-label gap, 3 px accent bar on the current
    // one.
    readonly property int settingsNavItemHeight: 40
    readonly property int settingsNavIndicatorWidth: 3
    readonly property int settingsNavIconGap: 10
    // Settings > Subtitles, language order (proto.css .lang-order .lo): 44 px rows, padded 12 px left and 8 px right,
    // 10 px gap, 18 px for the number; the "Add language" menu scrolls above 320 px.
    readonly property int langRowHeight: 44
    readonly property int langRowGap: 10
    readonly property int langRowNumberWidth: 18
    readonly property int langMenuMaxHeight: 320
    // Switch (proto.css .toggle): 40 x 22 px, 16 px knob, 3 px inset.
    readonly property int toggleWidth: 40
    readonly property int toggleHeight: 22
    readonly property int toggleKnobSize: 16
    readonly property int toggleInset: 3
    // Radio row (proto.css .radio-row): 14 px side padding, 18 px circle with a 2 px ring, 8 px dot.
    readonly property int radioRowPaddingH: 14
    readonly property int radioSize: 18
    readonly property int radioBorderWidth: 2
    readonly property int radioDotSize: 8
    // Form field (proto.css .field, .help): 6 px between label, input and help line, and between a help icon and its
    // text.
    readonly property int fieldGap: 6
    // Home featured item (proto.css .hero, proto.js --hero-h; docs/03-design.md "Pencere boyutu"): height is a share of
    // the window (74 % compact, 72 % wide); the text column is at most 760 px and 62 % (compact 66 %) of the width,
    // the overview at most 640 px and 3 lines; the title wraps to at most 2 lines.
    readonly property real heroHeightRatio: 0.72
    readonly property real heroHeightRatioSm: 0.74
    readonly property int heroBodyMaxWidth: 760
    readonly property real heroBodyWidthRatio: 0.62
    readonly property real heroBodyWidthRatioSm: 0.66
    readonly property int heroOverviewMaxWidth: 640
    readonly property int heroOverviewMaxLines: 3
    readonly property int heroTitleMaxLines: 2
    // Shelf track (proto.css .rail-track): room above / below the posters for the hover scale and the focus ring.
    // Top: half the growth of the tallest shelf poster (wide, 184 x 276) at the hover scale plus the ring's outset
    // (T-018 review: a fixed 10 px clipped the ring by ~1 px at 1440 px), so 11.
    readonly property int shelfPaddingTop: Math.ceil(posterWidthLg * posterRatio * (posterHoverScale - 1) / 2)
                                           + focusRingOffset + focusRingWidth
    readonly property int shelfPaddingBottom: 14
    // Shelf arrows (proto.css .rail-arrow): 44 px round button 8 px inside the shelf edge, surface at 92 %; a click
    // scrolls by 80 % of the shelf width. "See all" link: 2 px between the text and its chevron.
    readonly property int shelfArrowSize: 44
    readonly property int shelfArrowInset: 8
    readonly property color colorShelfArrowBg: "#EB151922"
    readonly property real shelfPageFraction: 0.8
    readonly property int seeAllGap: 2
    // Poster states (proto.css .poster .cap / .p-badges / .p-progress / .check-dot): badges 8 px inside the corner;
    // the hover caption is 10 px padded with a 28 px fade above the text (black 88 % -> 0); the progress line sits on a
    // black 55 % track; the offline badge moves up to 20 px when the progress line is shown; watched = 24 px success
    // circle with a 14 px check.
    readonly property int posterBadgeInset: 8
    readonly property int posterCaptionPadding: 10
    readonly property int posterCaptionFade: 28
    readonly property int posterCaptionTitleLine: 18
    readonly property color colorPosterProgressTrack: "#8C000000"
    readonly property int posterOfflineBadgeRaised: 20
    readonly property int watchedDotSize: 24
    readonly property int watchedDotIconSize: 14
    readonly property Gradient posterCaptionScrim: Gradient {
        orientation: Gradient.Vertical
        GradientStop {
            position: 0.0
            color: "#00000000"
        }
        GradientStop {
            position: 1.0
            color: "#E0000000"
        }
    }
    // "Continue watching" card (proto.css .land-item; docs/03-design.md "Pencere boyutu"): 16:9, 264 compact / 300
    // wide; text 12 px from the sides and 14 px from the bottom over a shade (black 80 % at the bottom -> 0 at 60 %);
    // full-width 4 px progress line on a white 20 % track; play hint = 48 px black 60 % circle with a 2 px white ring.
    readonly property int landscapeCardWidthSm: 264
    readonly property real landscapeRatio: 0.5625
    readonly property int cardTextInset: 12
    readonly property int cardTextBottom: 14
    readonly property color colorCardProgressTrack: "#33FFFFFF"
    readonly property int playHintSize: 48
    readonly property int playHintBorder: 2
    readonly property color colorPlayHintBg: "#99000000"
    readonly property color colorPlayHintRing: "#FFFFFF"
    readonly property Gradient cardShade: Gradient {
        orientation: Gradient.Vertical
        GradientStop {
            position: 0.4
            color: "#00000000"
        }
        GradientStop {
            position: 1.0
            color: "#CC000000"
        }
    }
    // Context menu (proto.css .menu): at least 220 px wide, 6 px padding, 36 px items with 10 px padding and icon gap,
    // separators 6 px above / below and 4 px in from the sides.
    readonly property int menuMinWidth: 220
    readonly property int menuPadding: 6
    readonly property int menuItemHeight: 36
    readonly property int menuItemPadding: 10
    readonly property int menuItemGap: 10
    readonly property int menuSeparatorMargin: 6
    readonly property int menuSeparatorInset: 4
    // Placeholder poster (proto.css .placeholder): 32 px icon, 14 px padding, 10 px gap, title 18 px lines.
    readonly property int placeholderIconSize: 32
    readonly property int placeholderPadding: 14
    readonly property int placeholderGap: 10
    readonly property int placeholderTitleLine: 18
    readonly property int placeholderTitleMaxLines: 4
    // Browse grid (proto.css .grid, .under, .page-head, .select; s03-browse): columns of at least the poster width with
    // a 16 px gap, 24 px between rows; title (20 px line) and year (18 px line) 8 px under the poster, the text of an
    // offline item at 55 %; the head row keeps 16 px between its parts and 24 px above the grid. Sort select: 36 px
    // pill, 14 / 12 px side padding, 8 px gaps.
    readonly property int gridRowGap: 24
    readonly property int gridUnderGap: 8
    readonly property int gridUnderTitleLine: 20
    readonly property int gridUnderSubLine: 18
    readonly property real gridOfflineTextOpacity: 0.55
    readonly property int gridSkeletonTitleTop: 10
    readonly property int gridSkeletonTitleHeight: 14
    readonly property real gridSkeletonTitleFraction: 0.7
    readonly property int gridSkeletonSubHeight: 12
    readonly property real gridSkeletonSubFraction: 0.3
    readonly property int gridSkeletonGap: 6
    readonly property int gridSkeletonCount: 18
    readonly property int pageHeadGap: 16
    readonly property int pageHeadBottom: 24
    readonly property int selectHeight: 36
    readonly property int selectPaddingLeft: 14
    readonly property int selectPaddingRight: 12
    readonly property int selectGap: 8
    // Empty state (proto.css .empty): 64 px above and below, an 80 px surface-2 circle around the icon, text at most
    // 520 px wide, the action 12 px below the text.
    readonly property int emptyPadding: 64
    readonly property int emptyIconCircle: 80
    readonly property int emptyTextMaxWidth: 520
    // Detail pages (proto.css .detail-hero, .detail-body, .detail-info, .facts, .hero-progress; proto.js --detail-h;
    // s05-series): the header takes 68 % of the window height (series: 60 px less) or what its text needs; poster 220 px
    // wide (compact 168), text column at most 820 px; progress bar under the buttons 240 px (series 200).
    readonly property real detailHeightRatio: 0.68
    readonly property int detailSeriesTrim: 60
    readonly property int detailPosterWidth: 220
    readonly property int detailPosterWidthSm: 168
    readonly property int detailInfoMaxWidth: 820
    readonly property int detailProgressWidth: 240
    readonly property int detailSeriesProgressWidth: 200
    readonly property int detailProgressGap: 10
    readonly property int metaDotSize: 3
    readonly property int metaGap: 10
    readonly property int metaRowGap: 6
    readonly property int factsColumnGap: 20
    readonly property int factsRowGap: 6
    readonly property int factsMaxWidth: 1100
    // Episode list (proto.css .season-bar, .ep): rows 4 px apart with 12 px padding, a 28 px number column, a 16:9 still
    // (208 px, compact 168), overview in 19 px lines; the next episode has a 3 px accent bar on its left edge.
    readonly property int episodeRowGap: 4
    readonly property int episodeRowPadding: 12
    readonly property int episodeNumberWidth: 28
    readonly property int episodeThumbWidthSm: 168
    readonly property int episodeOverviewLine: 19
    readonly property int episodeNextBarWidth: 3
    readonly property int episodeSideWidth: 76
    // Dialog with three buttons ("Cancel", "Start over", "Resume (00:28:40)") in one row.
    readonly property int dialogWidthChoice: 560
    // Top bar status pill (proto.css .status-pill): 32 px high, 12 px side padding, 56 px progress track.
    readonly property int statusPillHeight: 32
    readonly property int statusPillPadding: 12
    readonly property int statusPillBarWidth: 56
    readonly property int statusPillMaxWidth: 220
    // Setup screen (s01-setup .setup, .hello, .step, .fan): 640 px column, 520 px lead text, 32 px step number with a
    // 2 px ring; the poster fan is three 72 x 108 cards in a 200 x 120 box, the outer ones turned by 12 degrees.
    readonly property int setupMaxWidth: 640
    readonly property int setupLeadMaxWidth: 520
    readonly property int setupStepNumberSize: 32
    readonly property int setupStepNumberBorder: 2
    readonly property int setupFanWidth: 200
    readonly property int setupFanHeight: 120
    readonly property int setupFanCardWidth: 72
    readonly property int setupFanCardHeight: 108
    readonly property int setupFanCardBorder: 2
    readonly property int setupFanStep: 42
    readonly property int setupFanFirstX: 22
    readonly property real setupFanAngle: 12
    // Dark check mark on a success-colored circle (s01-setup .step.done .s-num).
    readonly property color colorTextOnSuccess: "#07210F"
    // Diagnostics panel (T-005 spike, Ctrl+Shift+D).
    readonly property int diagnosticsPanelWidth: 360
    readonly property int diagnosticsLabelWidth: 136
}
