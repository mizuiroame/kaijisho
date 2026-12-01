# SPDX-License-Identifier: AGPL-3.0-or-later


class DataError(Exception):
    """The source data isn't what the converter knows: it stops instead of guessing."""
