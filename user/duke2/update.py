# A snapshot of the Skink Max port's branch: new when the branch's newest
# commit isn't the template's (_commit), shown by that commit's date
url = "https://github.com/bleach86/Duke2Reconstructed/commits/skinkmax.atom"
pkgver = "0"


def fetch_versions(self, src):
    import re

    feed, status = self._fetch(src)
    self.status[src] = (bool(feed), status, 1 if feed else 0)
    if not feed:
        return []
    newest = re.search(
        r"Commit/([0-9a-f]{40})</id>.*?<updated>(\d+)-(\d+)-(\d+)T",
        feed,
        re.DOTALL,
    )
    pinned = re.search(
        r'^_commit = "([0-9a-f]{40})"',
        (self.template.template_path / "template.py").read_text(),
        re.MULTILINE,
    )
    if not newest or not pinned:
        return []
    if newest[1] == pinned[1]:
        return ["0"]
    return ["".join(newest.group(2, 3, 4))]
