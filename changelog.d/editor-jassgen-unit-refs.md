- **The editor's script declares the placed units and destructables a trigger names.** A map whose GUI triggers name
  a placed unit or destructable now gets a `war3map.j` that declares them and creates the unit into its variable,
  as World Editor 1.29.2 does, instead of a script the save's check refuses
  ([the generated script](docs/editor/map-script.md#placements-a-trigger-names)).
