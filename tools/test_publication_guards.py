"""Publication stays upstream-only until a separate approval change."""
from pathlib import Path
import unittest

WORKFLOW = Path(__file__).resolve().parents[1] / '.github/workflows/build.yml'

class PublicationGuards(unittest.TestCase):
    def test_pages_job_rejects_fork_repository(self):
        section = WORKFLOW.read_text().split('  pages:\n', 1)[1].split('  release:\n', 1)[0]
        self.assertIn("if: github.repository == 'melihkoray/phosphor' && github.ref == 'refs/heads/main' && github.event_name == 'push'", section)

    def test_release_job_rejects_fork_repository(self):
        section = WORKFLOW.read_text().split('  release:\n', 1)[1]
        self.assertIn("if: github.repository == 'melihkoray/phosphor' && startsWith(github.ref, 'refs/tags/v')", section)

if __name__ == '__main__':
    unittest.main()
