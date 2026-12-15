from driftdomain.ir.dsneeds import DsNeeds

__covers__ = (DsNeeds,)

STEPS = {"linker": {"relations": ["*"]}, "behaviour": {"relations": ["calls", "sends"], "fields": ["type"]},
         "derivation": {"fields": ["language"]}, "failures": {"fields": ["escape.*", "escapes"]}}


class TestDsNeeds:
    def test_needs_each_step_that_makes_a_relation_the_checks_read_in_key_order(self):
        """DS-1070: calls is made by ds's behaviour step, every relation by the linker; nothing read, nothing needed."""
        needs = DsNeeds(STEPS, set())
        assert needs.needs({"o_held": ("members", ("calls", ("Operation",)))}) == ["behaviour", "linker"]
        assert needs.needs({"verified": ("verifies", "to")}) == ["linker"]
        assert needs.needs({"refinesCycle": ("cycles", "refines")}) == ["linker"]
        assert needs.needs({}) == []

    def test_needs_each_step_that_writes_a_field_the_checks_read(self):
        """DS-1070 (w2:pS): derivation writes language, failures escape.<name>; a check over every field needs each
        step that writes one."""
        assert DsNeeds(STEPS, {"language"}).needs({}) == ["derivation"]
        assert DsNeeds(STEPS, {"escape.read"}).needs({}) == ["failures"]
        assert not DsNeeds.meets({"escapement"}, ["escape.*"]) and not DsNeeds.meets(set(), ["*"])

    def test_the_relations_of_a_closure_are_its_own_and_those_its_where_reads(self):
        spec = ("Requirement", "refines", "to", "from", "s", "w", [], (("tested", ("verifies", "to")),))
        assert DsNeeds.relations({"reached": ("closure", spec)}) == {"refines", "verifies"}
