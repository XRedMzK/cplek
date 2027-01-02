# Contributing to C Plek

You can open a pull request from a fork without a reviewer, an assigned issue or write access. For a first contribution, browse [good first issues](https://github.com/XRedMzK/cplek/labels/good%20first%20issue). The [milestones](https://github.com/XRedMzK/cplek/milestones) list work by release.

For a language change, start with a small example of the proposed syntax and describe what the compiler should accept or reject. A [proposal](https://github.com/XRedMzK/cplek/issues/new?template=proposal.yml) is useful when several designs are possible. You can send fixes, documentation and tests directly.

Follow [High-Level Stability, Low-Level Evolution](docs/stability.md). Document the contract of each new high-level interface and how to verify it. When replacing an implementation, run the same client code and contract tests against both versions. If a guarantee changes, describe the impact on existing callers and how they can migrate.

For an [optimization](docs/optimization.md), show the original expression and its replacement, explain why they agree for every input covered by the rule and include a way to inspect the generated code. Test the boundaries where the rule starts or stops applying.

## From fork to pull request

1. [Fork the repository](https://github.com/XRedMzK/cplek/fork) and clone your fork. Replace YOUR-LOGIN with your GitHub login.

   ```sh
   git clone https://github.com/YOUR-LOGIN/cplek.git
   cd cplek
   git remote add upstream https://github.com/XRedMzK/cplek.git
   git switch -c fix/diagnostic-location
   ```

2. Make one focused change. Follow the [build instructions](README.md#quick-start). Run the tests and check the diff.

   ```sh
   make -B test
   git diff --check
   ```

   While iterating, use `make -s list-suites` and `make -s test-suite SUITE=constants` to run one group. Run `make -B test` before submitting.

   All [tests](tests/README.md) run as native C Plek programs. Add a regression and check error codes, locations and structured fields where possible. For diagnostic changes, [refresh and review the examples](docs/diagnostics/README.md#maintaining-the-examples).

   For changes to the bootstrap subset, run `make bootstrap` on Linux x86-64. The [bootstrap guide](docs/bootstrap.md) lists the available constructs and explains how to start with an existing seed. Keep [the standalone compiler](bootstrap/plekc.plek) within that subset. Add an independent program or a rejection case to [the bootstrap tests](tests/native.plek).

3. Stage the files you changed, commit and push. For example, a test-only fix might use these commands.

   ```sh
   git add tests/native.plek
   git commit -m "Cover source locations after Unicode literals"
   git push -u origin HEAD
   ```

4. [Open a pull request](https://github.com/XRedMzK/cplek/compare) from your fork into `XRedMzK/cplek:main`. Choose a title that describes the change. It becomes the squash commit title. Explain how to reproduce the behavior and link any related issue. A draft is fine while work is in progress. Mark it ready when you want it considered for merging.

## How a change reaches main

Every change goes through a pull request, including changes by administrators. No approving review or code owner is required. Contributors can still discuss the code. Resolve open review threads before merging.

Three checks must pass on a branch up to date with `main`.

| Check | What runs |
| --- | --- |
| Native bootstrap | Verify the pinned seed, compare rebuilt stages, check diagnostic fixtures and compare the [public API](docs/api.md) |
| Native tests | Run the full C Plek regression suite with an empty tool search path |
| Native stack limits | Exercise a large recursive frame with a 1 MiB stack limit and heap cleanup with a 32 MiB address-space limit |

If GitHub requests permission to run Actions for a new contributor, a maintainer can [authorize that run](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/approve-runs-from-forks). This is separate from code review. CI uses hosted runners, a read-only token and no repository secrets. Keep credentials and private data out of examples, logs and fixtures.

If the base branch advances, use **Update branch** on GitHub if available, or update your PR branch locally.

```sh
git fetch upstream
git merge upstream/main
make -B test
git push
```

A maintainer with write access chooses whether to merge each PR. While checks are pending, they can [enable auto-merge](https://docs.github.com/en/pull-requests/how-tos/merge-and-close-pull-requests/automatically-merging-a-pull-request) for that PR. When all requirements already pass, use **Squash and merge**. New changes from a contributor without write access can turn off auto-merge. The maintainer then decides again. GitHub removes merged branches in this repository. You control branches in your own fork.

## Maintainer checklist

- Check the diff and the current head commit, especially changes to CI, build scripts and tests. Confirm that the proposed behavior matches the intended change.
- Keep the required job names stable. When replacing one, run both jobs first, update branch protection after the new job passes, then remove the old job.
- Never run untrusted fork code with write credentials. Use the existing `pull_request` workflow for builds and tests.
- Use labels and a milestone when they help people find the work. Neither is required to submit a PR.

## Community

Follow the [code of conduct](CODE_OF_CONDUCT.md). Report vulnerabilities through the [private reporting process](SECURITY.md). Submit only code and documentation you have the right to contribute under the project's [MIT license](LICENSE).
