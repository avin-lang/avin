# Avin documentation

This directory is the Juicer site published at **https://avinlang.dev/**. Pages link to one another by site paths
(`/spec/`), so read them on the site rather than here. Pages live in
`content/`, configuration in `site.toml`, and copied static files in `static/`.
Keep language documentation and compiler changes in the same repository.

From the repository root, with Juicer installed:

```sh
juicer build -s docs -d docs/public
juicer serve -s docs -L
```

The preview is available at http://localhost:8080/. Generated files in `public/`
are ignored. `.github/workflows/docs.yml` builds the site on every push to `dev` that touches
`docs/`, `library/` or `compiler/` and deploys it to GitHub Pages, for the address in the repository variable
`DOCS_BASE_URL`, or the Pages address until it is set.

The pages of `/library/` are the standard library's reference, written from the comments in
`library/`. They are ignored by git: the workflow writes them before it builds the site, and a preview
without them only lacks that section. To have them, write them first with a compiler built from this
checkout:

```sh
./compiler/avin doc --std --markdown -o docs/content/library
```

Pages use YAML frontmatter with `title`, `summary`, and optional navigation
`weight`. Start Markdown headings at `##`, since the theme supplies the page title.
Open an Avin snippet with ```` ```avin ````, which is highlighted, and what a program or a tool prints
with ```` ```text ````.

A complete program a page shows as one is run-checked: open its fence with ```` ```avin run ````
and follow it with a ```` ```text output ```` fence holding exactly what it prints (prose may sit
between the two). The compiler's corpus test (`corpus_tests.sysl`) builds every such program at
`-O0` and `-O2` and fails, naming the page and line, when it does not compile, does not exit 0, or
prints anything else. The words after the language do not change how the page renders. A fragment that is
not a whole program stays an unmarked `avin` fence.

`spec/` says what the language **is**, never what the compiler happens to do today. Implementation
status belongs only on `compiler/roadmap.md`. `spec/decisions.md` is the single list of decisions.

The `juicerapi`, `juicerdocs` and `juicercommon` themes are copies of `themes/` in
[juicer](https://github.com/sysl-lang/juicer) 0.5.0, to be copied again when juicer's change, with
its ISC license in `themes/LICENSE`.
They include prebuilt CSS and JavaScript, so the installed native Juicer command
can build the site without an asset toolchain. Make site-specific overrides
outside the vendored themes. One line differs from juicer's: `import` is coloured in
`juicerapi/layouts/_default/api-module.html`. Keep that until juicer's release notes say it colours the Import line.
