import pytest

from driftdomain.ir.dswalk import DsWalk

__covers__ = (DsWalk,)


class TestDsWalk:
    def test_each_entity_goes_to_the_checks_of_its_kind_a_check_over_a_base_under_each_kind_it_is_asked_of(self):
        """DS-1032: a check asked of Requirement and Verification is called under each; nothing read, no index."""
        run = DsWalk("C").run([("fieldUnknown", {}, ["Requirement", "Verification"])])
        assert run.startswith("void C::run(const Context& context, std::vector<drift::core::finding::Finding>& out) {\n")
        assert ("      case model::Kind::Requirement:\n        fieldUnknown(context, e, out);\n        break;\n"
                "      case model::Kind::Verification:\n        fieldUnknown(context, e, out);\n") in run
        assert "model.index()" not in run

    def test_a_set_a_check_reads_is_made_once_before_the_walk_and_passed_by_name(self):
        """DS-968: one pass over the relation's own, reserved first, never rehashed."""
        run = DsWalk("C").run([("noTest", {"verifies_to": ("verifies", "to")}, ["Requirement"])])
        assert '  static const std::string kVerifies("verifies");\n' in run
        assert "  verifies_to.reserve(verifies_to_count);  // made once, never rehashed\n" in run
        assert run.index("verifies_to.insert(relation.to)") < run.index("for (const auto& entry : model.entities())")
        assert "        noTest(context, verifies_to, e, out);\n" in run

    def test_two_checks_reading_one_name_as_two_sets_are_refused(self):
        with pytest.raises(ValueError, match="two checks of C read x as two different sets"):
            DsWalk("C").run([("a", {"x": ("verifies", "to")}, ["Requirement"]), ("b", {"x": ("verifies", "from")}, ["Verification"])])

    def test_every_set_is_named_once(self):
        """REQ-01435-1: what the checks read, each name once, as DsNeeds takes it."""
        made = [("a", {"x": ("verifies", "to")}, ["Requirement"]), ("b", {"x": ("verifies", "to"), "y": ("refines", "from")}, [])]
        assert DsWalk("C").every(made) == {"x": ("verifies", "to"), "y": ("refines", "from")}

    def test_a_member_binding_reaches_every_kind_of_a_base_by_the_refs_own_relation(self):
        """DS-1049: each holder's members by the relation ds keeps the ref as, kept when of its kinds."""
        reads = {"calls_held": ("members", ("calls", ("Operation", "Function")))}
        run = DsWalk("BehaviourChecks").run([("msgArity", reads, ["Message"])])
        assert "index.visitOfKind(kCalls, " in run
        assert "(member->kind == model::Kind::Operation || member->kind == model::Kind::Function))" in run

    def test_a_closure_is_walked_back_once_from_each_seed_where_it_holds_each_id_once(self):
        """DS-1030: R indexed by the end a step back starts at; one pass back from every seed."""
        spec = ("Requirement", "refines", "from", "to", "s", "true", (), ())
        text = DsWalk.closure("reaching", spec)
        assert "index.visitOfKind(kRefines, [&back](const model::Relation& relation) { back[relation.from].push_back(relation.to); });" in text
        assert "if (seed.second.kind == model::Kind::Requirement && holds(seed.second)) todo.push_back(seed.second.id);" in text
        assert "if (reaching.insert(from).second) todo.push_back(from);  // each id once: a cycle ends" in text

    def test_a_closure_of_one_step_has_no_seed_kind(self):
        """DS-1108: any(s in x.R where W(s)) is one step: x's end kept where W holds of s's."""
        text = DsWalk.closure("one", ("", "verifies", "to", "from", "s", "true", (), ()))
        assert "todo" not in text
        assert "      if (s != nullptr && holds(*s)) one.insert(relation.to);\n" in text

    def test_a_class_whose_checks_are_all_cycle_walks_writes_no_loop_over_the_entities(self):
        """DS-1103: the walks run before the entities; with no check per entity, no loop."""
        run = DsWalk("C").run([("refinesCycle", {"refinesCycle": ("cycles", "refines")}, [])])
        assert "refinesCycle(context, index, out);" in run
        assert "for (const auto& entry" not in run
