# Distribute firmware and apps that include Cortex

Foxie Products, LLC licenses original Cortex software under the [Mozilla Public License 2.0](../LICENSE). Review the [source provenance](../PROVENANCE.md) and the terms for each external dependency. This guide covers common integration decisions. Consult counsel about your specific distribution.

## Keep product code in separate files

You can statically link Cortex into firmware or include it in an app alongside separately authored proprietary files. The MPL applies at the file level. Keep drivers, product rules, credentials, screens and private algorithms in their own files and call Cortex through its interfaces. Changes to covered files, including templates and inline functions, stay covered. A new file containing copied covered code can also be a modification. Review generated and amalgamated sources carefully. See [MPL sections 1.7, 1.10 and 3.3](https://www.mozilla.org/en-US/MPL/2.0/) and [Mozilla’s FAQ](https://www.mozilla.org/en-US/MPL/2.0/FAQ/).

## Make the covered source available

When distributing executable form outside your organization, make the corresponding covered source available under the MPL, including your changes in the preferred editable form. Tell recipients how to obtain it by reasonable means in a timely manner, at no more than the cost of distribution. Preserve applicable notices and explain how to obtain the license. Your executable terms must preserve recipients’ rights to the covered source. See [MPL sections 3.1–3.4](https://www.mozilla.org/en-US/MPL/2.0/).

Provide the source with the download or give recipients a working link in accompanying notices, the app or the updater. A repository that requires credentials the recipient lacks cannot be the sole source location. Check third-party licenses separately for additional obligations.

## Match each binary to its source

A practical release process is to record the following for each factory image, OTA update and app build.

- Product version, build number and binary digest.
- Exact Cortex revision, selected files and local changes.
- Covered source location, license text and notices for the versions included.

Try the download with recipient-level access. Compare the retrieved files with the ones used to build that version. Keep earlier source versions identifiable when newer releases replace the default download.

Example notice for a product’s license screen

> This product includes Foxie Cortex under the Mozilla Public License 2.0. The covered source for build VERSION, including our changes, and the license are available at SOURCE_URL.

Replace both placeholders with the actual build and a recipient-accessible location.
