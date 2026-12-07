# 2D reference frames

Frame 90 of each 2D example, drawn by the Ebiten renderer moonBASIC used
before `internal/gfx2d`, so the GL renderer is checked against it:

    moon snapshot -src examples cmd/moon/testdata/render2d

They were taken from branch `cross-platform` (5af7659) with the same
`MOON_FIXED_DT` seeding of `Rnd`, camera shake and particles this branch
has, and the mouse pinned to (0, 0), which is what a hidden window reports.
