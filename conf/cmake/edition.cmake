# The edition name the application reports about itself. It reaches the sources as the
# LUSAN_EDITION compile definition of NEAppEdition.cpp.
set(LUSAN_EDITION "Free" CACHE STRING "Edition name the application reports about itself")

# The license the application names in its About box, passed as LUSAN_LICENSE.
set(LUSAN_LICENSE "Apache License 2.0" CACHE STRING "License the application names in its About box")

# The first year of the copyright notice. The last year is the year of the build.
set(LUSAN_COPYRIGHT_FIRST_YEAR 2023)

# The pages the Help menu opens. An empty address hides its menu entry.
set(LUSAN_DOCUMENTATION_URL "https://github.com/aregtech/areg-sdk-tools/blob/main/docs/README.md"
    CACHE STRING "Address of the user documentation")
set(LUSAN_GETTING_STARTED_URL "https://github.com/aregtech/areg-sdk/blob/master/docs/wiki/06d-setup-lusan.md"
    CACHE STRING "Address of the guide for the first start")
set(LUSAN_RELEASE_NOTES_URL "https://github.com/aregtech/areg-sdk-tools/blob/main/CHANGELOG.md"
    CACHE STRING "Address of the release notes")
set(LUSAN_ISSUES_URL "https://github.com/aregtech/areg-sdk-tools/issues/new"
    CACHE STRING "Address of the form to report an issue")
