# SlyForge reference format v1

The JSON is UTF-8. File paths and catalog keys are case-sensitive. All examples, comments, source and signatures are plain text. Render with textContent, including strings such as <sly/sdk.h>. Never evaluate snippets.

- `schema` is 1, `revision` is the input Git commit and `root` is the repository-relative SDK directory.
- `stats` counts `files`, `headers`, `publicHeaders`, `detailHeaders`, `symbols`, `api`, `headerApi`, `examples`.
- `groups[]` holds `id`, `title`, `summary`. Text fields here and in header metadata are objects with `en` and `nl`. IDs are core, behavior, ui, world, render, gameplay and internals.
- `headers[]` also indexes the two support files. Keys include `path` (relative to samples/sdk/include), `kind` (public, detail, rust or support), `group`, `title`, `summary`, `usage`, `include` (the recommended directive or empty), `guide` (relative to root), `related[]` and `includes[]` (other header paths), `source`, `symbols[]`, `api[]` (catalog names) and `examples[]`.
- `symbols[]` gives `name`, `qualified`, `kind`, `signature`, `line`, `endLine`, `comment`, `api[]`, `access` (public, internal or private) and `condition` (source guard or empty). Use the path, qualified name and line to identify overloads. Multiple fields can share a line. Source line spans are 1-based and inclusive. Public functions and constructors outside the catalog have an extra `note` (en/nl) explaining the declaration. These source notes carry no runtime test or platform guarantee.
- `examples[]` gives `kind` (sample, guide or fragment), `title` (en/nl), `path` (relative to root), `line`, `endLine`, `code`. Authored fragments have empty paths and zero line numbers. Excerpts may depend on surrounding declarations.
- `api[]` at the root is the original array from guide/API-CATALOG.json with additional `header` (same key as headers[].path), `lines[]` (declaration lines), `descriptionNl` (Dutch quick explanation) and `limitNl` (Dutch limit and availability details). Preserve punctuation, e.g. ui.focus and ui::focus select distinct overloads. IPC and CLI operations have no guest header. Original `source` points into the SDK's development layout. Use `header` to link to a shipped file. `status` and `proof` are metadata from the catalog. They do not establish platform support.
- Platform or host availability cannot be inferred from a C++ guard alone. Preserve the full permission and ABI strings. Slash-separated permissions can be alternatives or simultaneous requirements depending on the operation.

## Regeneration

Use Python 3.10 or later with the standard library. Run from the generator directory. Replace SDK_ROOT with the local downloads/slyforge-sdk directory from the intended Git revision. The generator reads the checkout directly and stores the revision supplied on the command line. It needs no network, Git client or compiler. The destination directory must already exist outside the SDK input directory.

```text
python -B export_sdk.py SDK_ROOT --revision 2d6095d2634cb5c2a6276530c594df369c42fcdd -o sdk-reference.json
python -B export_sdk.py SDK_ROOT --revision 2d6095d2634cb5c2a6276530c594df369c42fcdd -o sdk-reference.json --check
python -B test_export_sdk.py SDK_ROOT --revision 2d6095d2634cb5c2a6276530c594df369c42fcdd --reference sdk-reference.json
```

The second command checks the exact JSON bytes without writing. The tests compare the text of each included source file, symbol spans, declaration inventory, catalog fields, selected overloads and code excerpts. They check numeric limits and API identifiers in Dutch against the English entries. Source and example line endings are normalized to LF.

## Updating the SDK

The declaration reader covers the C, C++ and Rust constructs used in this kit. It retains conditional branches, public and private members, type aliases, enum values, named constants, macros and the garage icon list. Function-local variables and local implementation types remain visible in the source. When the kit changes, review the new declarations and catalog prose, update bilingual metadata, then revise counts only after checking the new inventory. Use the actual source revision for all three commands.

In this snapshot 31 public headers, two detail headers and two support files yield 1,641 indexed declarations. The 204 guest records link to 218 callable declarations. The other 34 records document developer IPC and CLI operations. There are 44 example placements, including 39 distinct code blocks across all files. Four fragments are authored specifically for the reference. The original 238 catalog examples are available separately. These checks cover source and documentation consistency. Compilation and in-game behavior require separate testing.
