from driftdomain.ir.model import Model
from driftdomain.ir.reopening import Reopening

__covers__ = (Reopening,)


class TestReopening:
    def test_a_text_joins_a_list_gathers_and_an_enum_is_kept(self, model: Model):
        rows = Reopening(model).specs()
        # item: status an enum (kept), note a text (joins), tags a list (gathers); special inherits them, owner its trait's
        assert '{"t:item", {{"owner", "note"}, {"tags"}}},' in rows
        assert '{"t:special", {{"owner", "note"}, {"tags"}}},' in rows

    def test_load_reads_the_merged_document_and_says_what_cannot_add_up(self, model: Model):
        before, after = Reopening(model).code()
        assert "const auto merged = drift::dd::store::Reopenings::merged(doc, kMerge, reopened);" in before
        assert 'report("W-ATTR-REOPENED", "warning", static_cast<int>(r.first), r.second);' in after
        assert "instances[r.first].kind >= 0" in after  # an external kind's instance is said nothing of, as the engine
