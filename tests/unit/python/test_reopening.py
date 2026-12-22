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
        assert "auto merged = drift::dd::store::Reopenings::merged(doc, kMerge, conflicts);" in before
        assert "reopened.push_back({first + r.id, r.attribute, r.message});" in after
        assert "at(first + r.id).kind >= 0" in after  # an external kind's instance is said nothing of, as the engine
