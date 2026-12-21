# Shipping a product with Cortex

Foxie Products, LLC licenses original Cortex software under [MPL-2.0](../LICENSE).
The repository is private during development. Repository access and permission
to redistribute the covered source are separate questions. Review the
[provenance record](../PROVENANCE.md) before choosing files for a product.

## Keep the boundary at source files

Compile the Cortex headers as supplied. Put device policy, commands, hardware
bindings, credentials and proprietary algorithms in product-owned files. Call
Cortex through its public API. Keep fixes to Cortex in its own files and
submit them upstream where practical. A new file containing copied covered
code can itself be a Modification under section 1.10. Moving code into a
different directory or changing its namespace does not change its license.

A larger work may statically link Cortex and separately authored proprietary
files. Those separate files can keep their own terms. Changes to covered
files, including templates and inline functions, remain covered. Do not put
confidential product logic in such files. Review generated code, amalgamated
sources and copied snippets individually before distribution. Other libraries
may impose independent obligations, including relinking requirements.

## Before distributing firmware or an application externally

1. Record the exact upstream commit, paths, license, notices and any local
   modifications. Preserve existing copyright, patent, warranty and attribution
   notices. Check third-party grants independently. Hold a file if its origin
   or redistribution rights are unclear.
2. Associate each shipped binary's SHA-256 and product version with the actual
   covered source used to build it. Include local changes in the preferred
   editable form. Supply the MPL text and identify covered files. Keep the
   source available under the MPL. A tag that can move is insufficient as a
   build record.
3. Tell recipients how to obtain that source by reasonable means in a timely
   manner, at no more than the cost of distribution. Ship the source with
   the download or give recipients a working source link in the updater,
   notices or accompanying documentation. A private Git URL inaccessible to
   recipients cannot serve as the only route.
4. Check the source as a recipient without developer credentials. Compare
   hashes with the release record. Verify that binary terms do not restrict
   recipients' rights in the covered source. Repeat for beta, factory, OTA
   and app distributions, and keep earlier versions identifiable.

Example notice to complete before shipping

> This product includes Foxie Cortex under the Mozilla Public License 2.0.
> The covered source for build [version and binary digest], including our
> changes, and a copy of the license are available at [recipient-accessible
> location].

Internal use alone does not trigger the MPL's external distribution duties.
Review transfers to other organizations, additional contractual restrictions
and other licenses with counsel. See [MPL sections 1 and 3](https://www.mozilla.org/MPL/2.0/)
and [Mozilla's FAQ, especially Q8–Q11](https://www.mozilla.org/MPL/2.0/FAQ/).
