import unittest
from ci_status import evaluate, JOBS, ARCHES

class StatusPolicy(unittest.TestCase):
    def setUp(self):
        self.jobs = dict.fromkeys(JOBS, "success")
        self.defender = dict.fromkeys(ARCHES, "UNAVAILABLE")
    def test_unavailable_is_not_technical_failure_or_release_pass(self):
        r = evaluate(self.jobs, self.defender)
        self.assertEqual(r["ci"], "PASS")
        self.assertEqual(r["release"], "BLOCKED")
        self.assertFalse(r["release_authorized"])
    def test_even_all_scanners_pass_requires_release_review(self):
        r = evaluate(self.jobs, dict.fromkeys(ARCHES, "PASS"))
        self.assertEqual(r["ci"], "PASS")
        self.assertFalse(r["release_authorized"])
    def test_build_and_clamav_failures_remain_failures(self):
        for name in JOBS:
            for value in ("failure", "skipped", "cancelled"):
                jobs = dict(self.jobs, **{name: value})
                self.assertEqual(evaluate(jobs, self.defender)["ci"], "FAIL")
    def test_defender_detection_or_error_is_failure(self):
        for status in ("DETECTION", "ERROR", "MISSING", "INVALID"):
            r = evaluate(self.jobs, dict(self.defender, **{ARCHES[0]: status}))
            self.assertEqual(r["ci"], "FAIL")
            self.assertFalse(r["release_authorized"])
    def test_missing_evidence_fails(self):
        self.assertEqual(evaluate(self.jobs, {})["ci"], "FAIL")
