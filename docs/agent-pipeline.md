# Three-agent development pipeline (v2)

This is an **opt-in, draft-only** GitHub Actions experiment. It replaces the earlier agent pipeline proposal; it has not been installed, executed against real provider accounts, or validated on GitHub-hosted runners. It does not change either OS. Review the changes on a separate branch and pilot documentation tasks before considering source edits.

## Design

1. An issue authored by the repository owner, labeled `agent-task` by the owner, starts a run pinned to the default-branch commit from the issue event. The global concurrency group allows one active run (GitHub may replace a pending run). The enable variable must be exactly `true`.
2. Gemini may research **only** the public question supplied in the issue. An empty public question skips its API call. Repository contents do not go to Gemini's search tool.
3. The OpenAI implementation stage (known in this project as Astra) receives the task, allowed file list, selected context, engineering rules, research and, on the second attempt, the prior candidate and audit. It returns full replacement text for explicitly authorized regular files through structured output. It receives no shell, tools, repository token, or filesystem access.
4. A separate validation job applies the candidate to the pinned original tree and records the Git tree ID. All subsequent consumers check the exact candidate digest, and both test and publish re-materialize the same tree and commit it locally. File names are validated even if they contain quotes, whitespace, traversal attempts or hidden segments; symlinks, submodules, rule files, verification paths, unsupported extensions and out-of-scope files are rejected. No raw unified diff or generated shell script is executed.
5. The same reusable `ci.yml` and canonical `run-checks.sh` run the existing GCC matrix for ordinary and automated work. Each candidate gets a fresh hosted runner, no provider keys, read-only GitHub permissions, an unprivileged user, a cleared environment and a separate network namespace. The trusted workflow records step outcomes and uploads bounded logs. There is no permissive fallback if namespace setup fails. This is defense in depth, **not** a hardened adversarial sandbox: source code can still alter verification behavior, consume resources or exploit runner/kernel vulnerabilities.
6. Claude gets the candidate, selected original files, research, both check outcomes and the last 12 KB of each log. It returns a structured verdict and report; failure of either test job's check step forces a changes verdict. The auditor cannot run commands or inspect arbitrary repository files. Missing evidence or failed infrastructure blocks publishing.
7. One revision is allowed. The final combined candidate is revalidated and retested from the original base, not applied on top of round one. A publish job without provider keys verifies the candidate and audit digests, checks that the base has not advanced, creates a new non-default branch and opens a draft PR. An unresolved audit may also produce a draft with verdict `changes`, never approval. No workflow step can intentionally merge.
8. Only the owner decides whether to proceed. Inspect the diff and artifacts, obtain independent CI and appropriate human/interactive review, and require protected-branch checks. A green audit and test matrix are neither hardware validation nor a security certification.

## Installation and configuration

Review the package against current main; preserve any unrelated workflow changes newer than the package. It creates `AGENTS.md`, the three scripts and two agent workflows, and revises `ci.yml`. Merge the installation only after normal CI succeeds. Do not overwrite existing local rules without review.

In repository Settings > Secrets and variables > Actions, configure these repository secrets using separate API projects with narrow budgets:

- `GEMINI_API_KEY`: Google Gemini API key.
- `OPENAI_API_KEY`: OpenAI API key.
- `ANTHROPIC_API_KEY`: Anthropic API key.

Configure repository **variables**:

| Variable | Required value |
|---|---|
| `AGENT_PIPELINE_ENABLED` | Leave unset/false until ready; set `true` to enable owner labeling. |
| `AGENT_ALLOW_CODE` | Leave unset/false for the pilot. Set `true` only after explicit security review and authorization. |
| `GEMINI_MODEL` | An API model ID supporting Google Search grounding (without the `models/` prefix). |
| `ASTRA_MODEL` | An OpenAI API model ID supporting Responses structured outputs. |
| `CLAUDE_MODEL` | An Anthropic API model ID supporting the Messages structured-output format. |

These are provider API calls, not the desktop/chat subscriptions, Claude Code OAuth, Gemini CLI or an interactive Codex agent. The chosen model IDs must actually be enabled in each API account and support the indicated features; no model is hardcoded or silently substituted. API calls can incur separate charges. The runner invokes at most five model requests per successful or failed full workflow attempt (one optional research, two implementations and two audits); per-request output and payload caps, deadlines, no retries, and owner-only labeling limit exposure but do **not** establish a dollar limit or cap provider-internal search charges. Set account-side rate limits and spending controls where available. A manually repeated run consumes a new allowance.

Use ephemeral GitHub-hosted runners only. Do not put API credentials on self-hosted test runners. Protect the default branch with required ordinary build checks, human review, and no bot bypass or force pushes. Ensure GitHub Actions is allowed to create PRs if you intend automated draft publication. The job grants write access only to publication. If the repository moves to an organization, revise the explicitly owner-only authorization rule rather than making it public.

PRs or pushes created with the repository `GITHUB_TOKEN` may not automatically execute normal CI (PR events may require approval). Check the Actions tab; approve any pending legitimate run or manually dispatch **Build checks** for the exact published branch. Require the actual normal `checks (gcc-13)` and `checks (current-gcc)` status checks before merging. Do not mistake the candidate audit for these independent checks.

## First pilot

Create the `agent-task` label. Write an issue yourself using plain JSON (not a Markdown fence). Use an existing small non-protected documentation file, or a new file dedicated to the pilot:

```json
{
  "task": "Create a short note explaining the distinction between simulator and physical hardware validation. Do not change any production code.",
  "files": ["docs/agent-pilot.md"],
  "context": [],
  "public_research": "Find the official QEMU documentation for its generic Arm virt platform, and provide the source URL."
}
```

Check the task and context are suitable for transmission to the external API providers before labeling. The owner-authored issue body is the single task manifest, not comments or arbitrary labels. Scope is an exact list of up to 16 paths to create or replace, with separately named read-only context files. The base README, AGENTS and architecture are also included; missing context, files over 24 KB or combined context over 100 KB are rejected. Candidate artifacts are limited to 80 KB, and model output is bounded. Paths under `docs/` must be Markdown; selected source under `shared/`, `drone-os/` and `ground-os/` is possible only with explicit code opt-in. Tests, build tooling, dotfiles, protected docs and rules are excluded; a broader change belongs in a separately reviewed human-driven workflow.

For pilot success, verify all of the following in Actions: only the intended model jobs received keys; candidate files and digests match; both checks completed; the audit describes limitations; the draft contains exactly the authorized changes and has a new branch; the normal PR CI can be independently triggered and finishes green. Then try an intentionally invalid scope and a failed test using a disposable review repo before enabling source edits. Do not enable source tasks until the runner security and budget controls have been tested and accepted.

Artifacts are retained seven days. They contain source, selected research and audit notes, or test logs; treat them as repository-confidential and never supply credentials in content. GitHub artifact names are exact and include the attempt number. To retry, use **rerun all jobs**, not just failed jobs, so artifacts and digests are from one attempt. Remove the label and reapply it after resolving an advanced base or changed issue. Check the run for any orphaned branch if publication fails after a push.

## Validation and limitations

Locally: 20 unit tests exercise policy, path rejection, exact scoped edits, SHA/tree/digest validation, provider failure cases and structured results using mocked APIs. Shell syntax and YAML syntax parsing were checked. The pinned action manifests were retrieved from GitHub at their exact commit IDs. The workspace was not used to execute provider requests or modify the repository. The workflow is new: live API formats/model compatibility, GitHub workflow execution (including reusable workflow semantics), runner isolation/resource limits, PR publication, actual charges, and the complete build/boot matrix remain unverified in this packaging environment. No `actionlint` binary was available.

The principal trade-off is deliberate: a constrained proposal agent and a text-only auditor reduce credential exposure at the cost of the interactive agents' ability to inspect the entire tree, run experiments and add regression tests. Keep using deeper interactive audit sessions, particularly for kernel, PCIe, DMA, protocol or other risk-sensitive code. Move any necessary test additions into separate reviewed changes. Treat candidate check outputs as diagnostic evidence, not a trusted oracle for malicious code.
