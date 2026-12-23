from driftdomain.ir.expressions import Expressions
from driftdomain.ir.loaders import Loaders
from driftdomain.ir.members import Members
from driftdomain.ir.model import Model
from driftdomain.ir.parsers import Parsers

__covers__ = (Loaders,)


def loaders(model):
    return Loaders(Expressions(model, Members(model)), Parsers())


class TestLoaders:
    def test_a_loader_parses_each_attribute_and_reports_what_breaks_its_type(self, model):
        text = loaders(model).loader(model.kinds["t:item"])
        assert "void Store::load_t_item(int id, const drift::dd::store::Ojson& j) {" in text
        assert "refused.insert({id, 2 /* status */});" in text and "report(" not in text  # said by free_<k>, below
        assert '  else in.present.insert(2 /* status */);' in text  # a default counts as present
        # DS-1133: read where the document holds them, each key found once and numbered, never copied
        assert "const drift::dd::store::Ojson& attrs = written_attrs != j.end() ? *written_attrs : kNone;" in text
        assert 'if (const auto w = attrs.find("status"); w != attrs.end() && !w->is_null())' in text
        assert "const int k = Store::key(key);" in text and "attrs.contains(" not in text
        assert "in.unknown.push_back(key);" in text

    def test_the_free_checks_are_made_from_what_the_store_holds_so_they_can_be_made_again(self, small):
        """DS-1363: a value refused, a required one missing, a key the kind does not declare, a name out of its pattern."""
        small["domains"][0]["entities"][0]["attributes"].append({"name": "size", "type": "int", "optional": False, "rules": []})
        model = Model(small)
        text = loaders(model).free_of(model.kinds["t:special"])
        assert "void Store::free_t_special(int id) {" in text and '" is not a " + std::string("status")' in text
        assert text.count("E-ATTR-TYPE") == 5 and text.count("E-ATTR-MISSING") == 1  # size alone is required, with no default
        assert "E-ATTR-UNKNOWN" in text and "E-NAME-PATTERN" in text
        assert "E-NAME-PATTERN" not in loaders(model).free_of(model.kinds["t:item"])

    def test_a_struct_whose_kind_declares_a_name_attribute_leaves_that_member_to_it(self, small):
        """DS-1363: the instance's name is the store's; one member serves one of the two."""
        assert "  o.name = in.name;" in loaders(Model(small)).loader(Model(small).kinds["t:item"])
        small["domains"][0]["entities"][1]["attributes"].append({"name": "name", "type": "text", "optional": False, "rules": []})
        model = Model(small)
        assert "  o.name = in.name;" not in loaders(model).loader(model.kinds["t:item"])

    def test_a_refused_enum_or_set_of_one_keeps_what_its_enum_does_not_hold_for_outside(self, small):
        """DS-1109: E-ATTR-TYPE as before, and the values outside the enum kept on the instance; a text keeps nothing."""
        small["domains"][0]["entities"][0]["attributes"].append({"name": "marks", "type": "set<status>", "optional": True, "rules": []})
        model = Model(small)
        text = loaders(model).loader(model.kinds["t:item"])
        held = 'drift::dd::store::Values::outside(*w, std::vector<std::string>{"draft", "approved"}); }'
        assert f'in.outside["status"] = {held}' in text and f'in.outside["marks"] = {held}' in text
        assert text.count("refused.insert(") == 5 and text.count("in.outside[") == 2  # status, note, tags, marks, owner

    def test_a_kind_with_a_pattern_checks_its_names(self, model):
        assert 'static const std::regex kPattern(std::string("^S-"));' in loaders(model).free_of(model.kinds["t:special"])

    def test_a_resolver_checks_each_refs_multiplicity_and_target(self, model):
        text = loaders(model).resolver(model.kinds["t:item"])
        assert "outside [0..*]" in text and "N-REF-OPEN" in text and "E-REF-KIND" in text
        assert "rel_t_item_uses.add(id, to);" in text

    def test_a_bare_name_is_looked_up_in_each_named_kinds_domain_in_turn(self, small):
        small["domains"][0]["entities"][0]["refs"][0]["target"] = ["item", "far:thing", "t:special"]
        m = Model(small)
        text = loaders(m).resolver(m.kinds["t:item"])
        assert text.index('to = lookup(std::string("t:") + t, takes);') < text.index('if (to < 0) to = lookup(std::string("far:") + t, takes);')
        assert text.count('std::string("t:") + t') == 1  # each domain once
        assert "    if (!root(t).empty()) {\n      to = lookup(t, takes);" in text  # a qualified name as written, by the one split rule (DS-957)

    def test_a_named_kind_nothing_loaded_declares_takes_an_unloaded_kind_of_its_domain(self, small):
        small["domains"][0]["entities"][0]["refs"][0]["target"] = ["item", "far:thing"]
        m = Model(small)
        assert '(at(to).kind < 0 && at(to).domain == "far")' in loaders(m).resolver(m.kinds["t:item"])

    def test_a_ref_to_any_kind_takes_every_instance_and_looks_a_bare_name_up_in_its_own_domain(self, small):
        small["domains"][0]["entities"][0]["refs"][0]["target"] = "*"
        small["domains"][0]["entities"][0]["refs"][0].pop("inverse")  # a ref to * has none (DS-956)
        m = Model(small)
        text = loaders(m).resolver(m.kinds["t:item"])
        assert "if (!(true))" in text and 'lookup(std::string("t:") + t, takes)' in text

    def test_transitions_report_a_move_they_do_not_allow(self):
        text = Loaders.transition_lines("status", {("draft", "approved")})
        assert '{{"draft", "approved"}}' in text and "E-TRANSITION" in text

    def test_rules_report_when_they_do_not_hold(self, model):
        text = loaders(model).rules_of(model.kinds["t:item"])
        assert 'if (!(at(id).keys.count(0 /* note */) > 0)) report("W-ITEM-NOTED", "warning", id,' in text


class TestLoadersRevisions:
    def test_a_ref_to_kinds_whose_names_carry_a_revision_settles_unpinned_and_drifting_names_first(self):
        import json
        import pathlib

        from driftdomain.ir.model import Model

        m = Model(json.loads((pathlib.Path(__file__).parents[2] / "fixtures" / "engine" / "revisions.ir.json").read_text(encoding="utf-8")))
        x = Expressions(m, Members(m))
        loaders = Loaders(x, Parsers())
        refines = m.ref("spec:requirement", "refines")
        code = loaders.revision_lines(refines)
        assert "for (int k : {0}) if (cut == std::string::npos) cut = revisions.pinned(k, t);" in code
        assert "if (cut == std::string::npos && (true)) {" in code  # the ref names only such kinds: unpinned
        assert '"W-REVISION-DRIFT", "warning"' in code and "rel_spec_requirement_refines.add(id, to);" in code
        about = m.ref("spec:note", "about")  # requirement|note: unpinned only when that base is loaded
        assert 'revisions.latest(t, {"spec"}) >= 0' in loaders.revision_lines(about)
        assert loaders.revision_lines(m.ref("spec:requirement", "refines")).count("continue;") == 2

    def test_a_ref_to_no_kind_whose_names_carry_a_revision_resolves_names_only(self, model):
        assert Loaders(Expressions(model, Members(model)), Parsers()).revision_lines(model.ref("t:item", "uses")) == ""
