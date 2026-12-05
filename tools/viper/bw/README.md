# Viper black-and-white screen: Shard storm (task 2731)

The design Will picked in #2731 and the generators its implementation (#2732) uses. The spec is
[docs/plans/2729-viper-bw-screen.md](../../../docs/plans/2729-viper-bw-screen.md).

- `panel.py`: writes `machines/viper/panel.svg.fragment` (93 nodes, 16 palette entries = 4 greys × 4
  stroke weights; Drive picks the weight). `--check` only asserts.
- `tables.py`: prints `kPop`, the note pop's spring, for `machines/viper/tables.h`.
- `preview/`: the float reference and study page. `sh preview/build.sh OUT.html` assembles one
  offline HTML file (keep it out of the checkout). `dspec.js` is the spec in floats. `model.js`
  mirrors core.h/engine.cpp with Filter's #2730 meaning. Every `localStorage` access is wrapped,
  because Todoboy's viewer sandbox throws on it.
