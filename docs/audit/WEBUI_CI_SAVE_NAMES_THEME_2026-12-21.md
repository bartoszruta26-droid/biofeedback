# WebUI CI receipt: save deadline, label reuse, and contrast recovery

Date: 2026-12-21 UTC. The jobs below ran on the pull-request merge refs, not on releases. The first parent was `f9c6ce1c7d7c441cb0970ab9d2108ca211ff3855` in all three cases. The logged checkout SHA, second parent, and every changed file blob were checked against the pull request. Each head had three successful workflows in the Actions listing: WebUI API client, security-regression, and patient-log-privacy-regression. The counts below are from the webui job only.

| Pull request | Head | Logged merge ref SHA | Job | Node tests |
|---|---|---|---|---|
| [#1785](https://github.com/bartoszruta26-droid/biofeedback/pull/1785) | `de61c127ad16bac8a194dfbd8aef1134913ae0c8` | `b11035574b1eb949901efc6a72f5496999247a99` | [webui](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50835022632/job/156891935863) | 294/294 |
| [#1786](https://github.com/bartoszruta26-droid/biofeedback/pull/1786) | `18dbfa977f01f84285a825a6a9ba9ef5cd324526` | `77e965f1f705c58557ccea859df425e775dd3b1a` | [webui](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50837126730/job/156899287214) | 293/293 |
| [#1787](https://github.com/bartoszruta26-droid/biofeedback/pull/1787) | `5f42cb0183b7a37141a6e2372c3f86f5674e549f` | `07a36710df078dcba86c0d47f9a157ac4562bc28` | [webui](https://github.com/bartoszruta26-droid/biofeedback/actions/runs/50840665436/job/156911678531) | 293/293 |

New cases confirmed by individual passing lines in the job output:

- #1785: a write adapter that fulfills after its deadline cannot confirm a save, separately for headers and response body. This confirms client handling, not whether any server persisted a write.
- #1786: a refreshed card and both selectors use the same formatted name. The CI case verifies formatting reuse and visible labels, not real-browser speed.
- #1787: after an unreadable cross-tab theme preference, focus and visible contrast stay unchanged until a later notification can read current storage. This uses a DOM test double, not a browser or screen reader.

The jobs cover three separate trees. No combined-tree run, main-branch change, deployment, or installation is asserted by this receipt.
