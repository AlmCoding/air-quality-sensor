"""Tests for parsing and annotating air-quality log records."""

import unittest
from datetime import datetime

import numpy as np

from parse_logs import (
    MORNING_MARKER,
    NIGHT_MARKER,
    RECORD_DTYPE,
    SWISS_TIMEZONE,
    mark_time_samples,
)


class MarkTimeSamplesTests(unittest.TestCase):
    def test_marks_nearest_sample_per_target_and_local_date(self) -> None:
        sample_times = [
            datetime(2026, 1, 15, 6, 56, tzinfo=SWISS_TIMEZONE),
            datetime(2026, 1, 15, 7, 3, tzinfo=SWISS_TIMEZONE),
            datetime(2026, 1, 15, 22, 59, tzinfo=SWISS_TIMEZONE),
            datetime(2026, 1, 15, 23, 4, tzinfo=SWISS_TIMEZONE),
            datetime(2026, 1, 16, 7, 2, tzinfo=SWISS_TIMEZONE),
            datetime(2026, 1, 16, 22, 58, tzinfo=SWISS_TIMEZONE),
            datetime(2026, 1, 16, 23, 2, tzinfo=SWISS_TIMEZONE),
        ]
        records = np.array(
            [
                (
                    int(sample_time.timestamp()),
                    sample_time.isoformat(sep=" "),
                    500,
                    20.0,
                    40.0,
                    0,
                    0,
                )
                for sample_time in sample_times
            ],
            dtype=RECORD_DTYPE,
        )

        marked = mark_time_samples(records)

        marked_values = dict(
            zip(
                marked["unix_timestamp"][marked["time_marker"] != 0],
                marked["time_marker"][marked["time_marker"] != 0],
            )
        )
        self.assertEqual(
            marked_values,
            {
                int(sample_times[1].timestamp()): MORNING_MARKER,
                int(sample_times[2].timestamp()): NIGHT_MARKER,
                int(sample_times[4].timestamp()): MORNING_MARKER,
                int(sample_times[5].timestamp()): NIGHT_MARKER,
            },
        )
        self.assertFalse(records["time_marker"].any())

    def test_leaves_markers_unset_when_samples_are_far_from_targets(self) -> None:
        sample_time = datetime(2026, 1, 17, 20, 36, tzinfo=SWISS_TIMEZONE)
        records = np.array(
            [
                (
                    int(sample_time.timestamp()),
                    sample_time.isoformat(sep=" "),
                    500,
                    20.0,
                    40.0,
                    0,
                    0,
                )
            ],
            dtype=RECORD_DTYPE,
        )

        marked = mark_time_samples(records)

        self.assertEqual(int(marked["time_marker"][0]), 0)


if __name__ == "__main__":
    unittest.main()
