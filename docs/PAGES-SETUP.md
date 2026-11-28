# Fork installer site — prepared, not deployed

## Repository configuration

GitHub Pages for `Tumtum2814/phosphor` is configured with build source **GitHub Actions** (`build_type=workflow`), HTTPS enforced. Intended URL: https://tumtum2814.github.io/phosphor/ . Pages configuration alone does not deploy a site; no deployment was requested as part of this preparation.

At configuration time the fork had no registered Actions workflows/runs. An attempt to disable the inherited Build workflow by filename returned 404 because GitHub had not registered it in the fork. It was not successfully disabled remotely; do not assume it is disabled. The guard changes below exist on `feat/plugin-system`, not `main` until separately approved.

## Prepared safety controls

- `docs/index.html` identifies the experimental fork and retains Melih Koray's upstream credit.
- No active flash component, ESP Web Tools script, firmware download link or manifest reference appears in the prepared page. Installation is explicitly unavailable.
- Browser prototypes are distinguished from actual firmware functionality. There is no approved fork firmware release.
- The inherited build workflow's Pages and release jobs are restricted to the original upstream repository, preventing this fork from deploying firmware via those jobs once these changes are adopted.
- No new deployment workflow is provided or run. Existing `docs/manifest.json` is retained as upstream source, not used by the landing page and not deployed.
- Nothing is merged into `main`; no tags/releases or firmware artifacts are published by this task.

## Before any future site deployment

1. Obtain approval to publish the landing page. Use a separate static-site-only workflow that packages an explicit allowlist (landing HTML and required images), NOT the entire `docs/` directory. Exclude `manifest.json`, `firmware/`, `.bin` files, and build artifacts.
2. Keep site-only publication separate from firmware publication. Configure the `github-pages` deployment environment for the chosen approved deployment branch and permissions as needed.
3. Run `python3 tools/test_installer_page.py` and `python3 tools/test_publication_guards.py`; inspect the exact uploaded Pages artifact for excluded files before deployment.
4. Verify the resulting HTTPS URL after deployment and confirm that no flash control or firmware files can be accessed. Never claim the future URL is live merely because Pages configuration exists.

## Before enabling fork firmware installation

This requires a separate explicit approval and tested firmware plugins. Review hardware behavior, recovery/backups, release version/provenance, manifest offsets, binary checksums and asset licensing. Replace upstream-only publication guards deliberately only after defining an approval gate. Do not enable inherited main-push publication by accident.
