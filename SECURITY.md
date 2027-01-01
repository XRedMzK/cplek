# Security policy

C Plek is a prototype. The current `main` branch is the target for security fixes.

## Reporting a vulnerability

Use [GitHub private vulnerability reporting](https://github.com/XRedMzK/cplek/security/advisories/new). Keep sensitive reports, reproductions and logs out of public issues and pull requests.

Include as much of the following as you can provide safely.

- The commit, operating system, CPU architecture and compiler version
- A minimal, non-sensitive source file and the command you used
- Expected and observed behavior, including the diagnostic code if present
- The impact and any conditions needed to observe it

Remove secrets and personal information. A maintainer can follow up privately in the advisory.

## Working with untrusted contributions

A build can execute scripts, and `plekc run` executes a native program. Inspect the changes before running them locally. Use an isolated environment without credentials for unfamiliar code. Keep the public pull request workflow on GitHub-hosted runners with read-only permissions.
