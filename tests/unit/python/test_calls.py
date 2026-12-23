import pytest

from driftdomain.ir.calls import Calls
from driftdomain.ir.expressions import Expressions
from driftdomain.ir.members import Members

__covers__ = (Calls,)

ENV = {"": ("id", "t:item")}


@pytest.fixture
def x(model):
    return Expressions(model, Members(model))


class TestCalls:
    def test_a_call_the_generator_does_not_translate_is_refused(self, x):
        with pytest.raises(ValueError, match="no function names"):
            x.calls.call({"call": "names", "args": [{"path": ["uses"]}]}, ENV, "t")

    def test_empty_and_count_read_a_collection(self, x):
        assert x.calls.call({"call": "empty", "args": [{"path": ["uses"]}]}, ENV, "t") == (
            "rel_t_item_uses.targets(id).empty()", ("bool",))
        assert x.calls.call({"call": "count", "args": [{"path": ["uses"]}]}, ENV, "t")[1] == ("int",)

    def test_written_needs_a_step(self, x):
        assert x.calls.call({"call": "written", "args": [{"path": ["note"]}]}, ENV, "t")[0] == 'at(id).keys.count(0 /* note */) > 0'
        with pytest.raises(ValueError, match="written takes a path to an attribute or a ref"):
            x.calls.call({"call": "written", "args": [{"path": []}]}, ENV, "t")

    def test_written_of_a_bound_records_field_asks_the_record(self, x):
        env = {"p": ("q1_p", ("json",)), "": ("id", "t:item")}
        assert x.calls.call({"call": "written", "args": [{"path": ["p", "default"]}]}, env, "t") == (
            '(q1_p.is_object() && q1_p.contains("default") && !q1_p.at("default").is_null())', ("bool",))

    def test_base_reads_a_text_or_an_entity_only(self, x):
        assert x.calls.call({"call": "base", "args": [{"path": []}]}, ENV, "t") == ("drift::dd::store::Values::baseOf(at(id).name)", ("text",))
        with pytest.raises(ValueError, match="revision takes a text or an entity"):
            x.calls.call({"call": "revision", "args": [{"lit": 1}]}, ENV, "t")

    def test_stem_and_one_edit_apart_call_the_runtime_values(self, x):
        assert x.calls.call({"call": "stem", "args": [{"path": ["note"]}]}, ENV, "t") == (
            "drift::dd::store::Values::stem(get_t_item_note(id))", ("text",))
        code, kind = x.calls.call({"call": "one-edit-apart", "args": [{"path": ["note"]}, {"lit": "cobol"}]}, ENV, "t")
        assert code == 'drift::dd::store::Values::oneEditApart(get_t_item_note(id), std::string("cobol"))' and kind == ("bool",)
        with pytest.raises(ValueError, match="stem takes a text or an entity"):
            x.calls.call({"call": "stem", "args": [{"lit": 1}]}, ENV, "t")

    def test_no_cycle_adds_its_walk_once(self, x):
        for _ in range(2):
            code, _ = x.calls.call({"call": "no-cycle", "args": [{"path": ["uses"]}]}, ENV, "t")
        assert code == "no_cycle_rel_t_item_uses(id)"
        assert x.members.decls == ["bool no_cycle_rel_t_item_uses(int start) const;"]


class TestCallsJoin:
    def test_join_puts_the_separator_between_a_lists_texts_or_a_refs_names(self, model):
        x = Expressions(model, Members(model))
        env = {"v": ("v_v", "t:item"), "": ("v_v", "t:item")}
        code, typ = x.calls.call({"call": "join", "args": [{"path": ["v", "tags"]}, {"lit": "/"}]}, env, "t")
        assert (code, typ) == ('drift::dd::store::Values::join(get_t_item_tags(v_v), std::string("/"))', ("text",))
        code, _ = x.calls.call({"call": "join", "args": [{"path": ["v", "uses"]}, {"lit": " + "}]}, env, "t")
        assert "for (int t_ : rel_t_item_uses.targets(v_v))" in code and "at(t_).name" in code
        with pytest.raises(ValueError, match="join takes a ref's instances or a list of texts, not a text"):
            x.calls.call({"call": "join", "args": [{"path": ["v", "note"]}, {"lit": ","}]}, env, "t")


class TestCallsOfTheEngine:
    ENV = {"v": ("v_v", "t:item"), "": ("v_v", "t:item")}

    def call(self, model, fn, *args):
        return Expressions(model, Members(model)).calls.call({"call": fn, "args": list(args)}, self.ENV, "t")

    def test_folder_kind_and_unknown_read_the_instance(self, model):
        assert self.call(model, "folder", {"path": ["v"]}) == ("folder(v_v)", ("text",))
        assert self.call(model, "kind", {"path": ["v"]}) == ("kind_name(v_v)", ("text",))
        assert self.call(model, "unknown", {"path": ["v"]}) == ("at(v_v).unknown", ("list", "list<text>"))
        with pytest.raises(ValueError, match="folder takes an entity, not a text"):
            self.call(model, "folder", {"path": ["v", "note"]})

    def test_kind_names_each_kind_without_domain_or_modules(self, model):
        x = Expressions(model, Members(model))
        x.calls.call({"call": "kind", "args": [{"path": ["v"]}]}, self.ENV, "t")
        body = x.members.helpers[-1]
        assert 'kNames{"item", "special"}' in body and "throw drift::dd::store::Skip{}" in body

    def test_resolved_holds_for_an_instance_and_not_for_a_name_nothing_holds(self, model):
        x = Expressions(model, Members(model))
        assert x.calls.call({"call": "resolved", "args": [{"path": ["v"]}]}, self.ENV, "t") == ("true", ("bool",))
        x.named["v_u"] = "v_u_name"
        env = dict(self.ENV, u=("v_u", "t:item"))
        assert x.calls.call({"call": "resolved", "args": [{"path": ["u"]}]}, env, "t") == ("(v_u >= 0)", ("bool",))
        assert x.calls.call({"call": "resolved", "args": [{"lit": "x"}]}, env, "t")[0] == '(static_cast<void>(std::string("x")), false)'

    def test_same_compares_sets_or_lists_and_targets_gives_a_refs_written_names(self, model):
        assert self.call(model, "same", {"path": ["v", "tags"]}, {"path": ["v", "tags"]})[0] == \
            "drift::dd::store::Values::same(get_t_item_tags(v_v), get_t_item_tags(v_v))"
        assert self.call(model, "same", {"path": ["v", "uses"]}, {"path": ["v", "uses"]})[0].startswith("drift::dd::store::StoreBase::same(")
        with pytest.raises(ValueError, match="same takes two sets or two lists, not a set and a list"):
            self.call(model, "same", {"path": ["v", "uses"]}, {"path": ["v", "tags"]})
        assert self.call(model, "targets", {"path": ["v", "uses"]}) == ('wrote(v_v, "uses")', ("list", "list<text>"))
        with pytest.raises(ValueError, match="targets takes a path to a ref"):
            self.call(model, "targets", {"path": ["v", "note"]})

    def test_plural_picks_one_for_one_and_many_otherwise(self, model):
        code, t = self.call(model, "plural", {"lit": 1}, {"lit": "item"}, {"lit": "items"})
        assert t == ("text",) and code.startswith("(1 == 1 ? std::string(")

    def test_first_and_rest_of_a_list_read_its_values(self, model):
        assert self.call(model, "first", {"path": ["v", "tags"]}) == ("drift::dd::store::Values::first(get_t_item_tags(v_v))", ("text",))
        assert self.call(model, "rest", {"path": ["v", "tags"]}) == \
            ("drift::dd::store::Values::rest(get_t_item_tags(v_v))", ("list", "list<text>"))
        with pytest.raises(ValueError, match="first takes a list, not a text"):
            self.call(model, "first", {"path": ["v", "note"]})

    def test_key_joins_its_arguments_each_ended_by_a_unit_separator(self, model):
        code, t = self.call(model, "key", {"path": ["v"]}, {"path": ["v", "note"]})
        assert t == ("text",) and code == '(at(v_v).qname() + "\\x1f" + get_t_item_note(v_v) + "\\x1f")'

    def test_closure_walks_a_ref_at_any_depth_in_a_member_of_its_own(self, model):
        x = Expressions(model, Members(model))
        code, t = x.calls.call({"call": "closure", "args": [{"path": ["v", "uses"]}]}, self.ENV, "t")
        assert (code, t) == ("closure_t_item_uses(v_v)", ("set", "t:item"))
        body = x.members.helpers[-1]
        assert "const auto& start = rel_t_item_uses.targets(from);" in body and "for (int m : rel_t_item_uses.targets(n))" in body
        assert "if (!seen.insert(n).second) continue;" in body
        with pytest.raises(ValueError, match="closure walks a ref, and t:item's note is a text"):
            x.calls.call({"call": "closure", "args": [{"path": ["v", "note"]}]}, self.ENV, "t")

    def test_member_climbs_a_ref_back_to_its_kind_and_reads_what_each_holds(self, small):
        """DS-958: member(x.R, name) as a member function per kind and ref, over the kind's contains refs."""
        from driftdomain.ir.model import Model
        small["domains"][0]["entities"][0]["refs"].append(
            {"name": "parts", "target": "item", "min": 0, "max": None, "base": "contains", "inverse": "whole", "rules": []})
        x = Expressions(Model(small), Members(Model(small)))
        code, t = x.calls.call({"call": "member", "args": [{"path": ["v", "uses"]}, {"lit": "go"}]}, self.ENV, "t")
        assert (code, t) == ('member_t_item_uses(v_v, std::string("go"))', ("set", "t:item"))
        body = x.members.helpers[-1]
        assert "for (int m : rel_t_item_parts.targets(t)) held.push_back(m);" in body
        assert "const auto& bases = rel_t_item_uses.inOrder(t);" in body  # as written, as ds climbs (DS-958)
        assert "std::sort(up" not in body
        assert "return found.size() == 1 ? found : std::vector<int>{};" in body  # the one overload, else none
        named, _ = x.calls.call({"call": "member", "args": [{"path": ["v", "uses"]}, {"path": ["v"]}]}, self.ENV, "t")
        assert named.startswith("member_t_item_uses(v_v, [&](const std::string& n_)") and named.endswith("(at(v_v).name))")

    def test_member_is_refused_without_a_ref_back_to_its_kind_or_anything_held(self, model):
        x = Expressions(model, Members(model))
        with pytest.raises(ValueError, match="member climbs a ref from t:item back to t:item, and note is not one"):
            x.calls.call({"call": "member", "args": [{"path": ["v", "note"]}, {"lit": "go"}]}, self.ENV, "t")
        with pytest.raises(ValueError, match="member reads what t:item holds, and it holds nothing"):
            x.calls.call({"call": "member", "args": [{"path": ["v", "uses"]}, {"lit": "go"}]}, self.ENV, "t")

    def test_each_and_unqualified_call_the_runtime_values(self, model):
        """DS-958: each(records, key) and unqualified(x), Values for the engine and the store alike."""
        x = Expressions(model, Members(model))
        code, t = x.calls.call({"call": "unqualified", "args": [{"path": ["v", "note"]}]}, self.ENV, "t")
        assert (code, t) == ("drift::dd::store::Values::unqualified(get_t_item_note(v_v))", ("text",))
        code, t = x.calls.call({"call": "unqualified", "args": [{"path": ["v", "tags"]}]}, self.ENV, "t")
        assert t == ("list", "list<text>") and code.startswith("drift::dd::store::Values::unqualified(")
        with pytest.raises(ValueError, match="unqualified takes a text or a list of texts, not a bool"):
            x.calls.call({"call": "unqualified", "args": [{"lit": True}]}, self.ENV, "t")
        with pytest.raises(ValueError, match="each takes a key, a text"):
            x.calls.call({"call": "each", "args": [{"path": ["v", "tags"]}, {"lit": 1}]}, self.ENV, "t")

    def test_a_groups_first_is_its_first_member_and_its_rest_the_others(self, model):
        env = dict(self.ENV, g=("v_g", ("group", "t:item")), c=("v_c", ("cycle", "t:item")))
        x = Expressions(model, Members(model))
        assert x.calls.call({"call": "first", "args": [{"path": ["g"]}]}, env, "t") == \
            ("drift::dd::store::Values::first(v_g.ids)", ("entity", "t:item"))
        assert x.calls.call({"call": "rest", "args": [{"path": ["g"]}]}, env, "t")[1] == ("set", "t:item")
        assert x.calls.call({"call": "first", "args": [{"path": ["c"]}]}, env, "t") == \
            ("drift::dd::store::Values::first(v_c.names)", ("text",))
        assert x.calls.call({"call": "count", "args": [{"path": ["c"]}]}, env, "t")[0] == "static_cast<int>(v_c.names.size())"


class TestCallsPredicate:
    @pytest.fixture
    def forms(self):
        import json
        import pathlib

        from driftdomain.ir.model import Model

        m = Model(json.loads((pathlib.Path(__file__).parents[2] / "fixtures" / "engine" / "forms.ir.json").read_text(encoding="utf-8")))
        return Expressions(m, Members(m))

    def test_a_predicate_is_a_member_of_its_own_that_ends_a_call_back_into_itself(self, forms):
        env = {"r": ("v_r", "driftspec:requirement"), "": ("v_r", "driftspec:requirement")}
        assert forms.calls.call({"call": "realised", "args": [{"path": ["r"]}]}, env, "driftspec") == ("pred_realised(v_r)", ("bool",))
        assert forms.members.decls.count("bool pred_realised(int p_r);") == 1
        body = forms.members.helpers[forms.members.decls.index("bool pred_realised(int p_r);")]
        assert "if (!busy.insert(key).second) return false;" in body
        assert "pred_realised(q1_c)" in body  # the recursive call, inside the all over refined-by
        assert "busy.erase(key);\n    throw;" in body  # an absent value inside is absent to the caller

    def test_a_predicate_called_with_what_is_no_instance_or_with_too_few_is_refused(self, forms):
        env = {"r": ("v_r", "driftspec:requirement"), "": ("v_r", "driftspec:requirement")}
        with pytest.raises(ValueError, match="realised takes instances, and is called with a text"):
            forms.calls.call({"call": "realised", "args": [{"lit": "x"}]}, env, "driftspec")
        with pytest.raises(ValueError, match="realised takes 1 instances, called with 0"):
            forms.calls.call({"call": "realised", "args": []}, env, "driftspec")


class TestCallsOfDs973:
    def test_split_cuts_a_text_or_a_name_and_unique_keeps_each_value_once(self, x):
        code, typ = x.expr({"call": "unique", "args": [{"call": "split", "args": [{"path": ["note"]}, {"lit": ","}]}]}, ENV, "t")
        assert code == 'drift::dd::store::Values::unique(drift::dd::store::Values::split(get_t_item_note(id), std::string(",")))'
        assert typ == ("list", "list<text>")

    def test_split_outside_quotes_is_the_runtimes_quote_aware_split(self, x):
        """DS-1088: split-outside-quotes(x, sep), Values::splitOutsideQuotes for the engine and the store alike."""
        code, typ = x.expr({"call": "split-outside-quotes", "args": [{"path": ["note"]}, {"lit": ";"}]}, ENV, "t")
        assert code == 'drift::dd::store::Values::splitOutsideQuotes(get_t_item_note(id), std::string(";"))'
        assert typ == ("list", "list<text>")

    def test_if_evaluates_only_the_side_chosen_and_both_sides_are_of_one_type(self, x):
        code, typ = x.expr({"call": "if", "args": [{"call": "written", "args": [{"path": ["note"]}]}, {"path": ["note"]},
                                                   {"lit": "none"}]}, ENV, "t")
        assert code == '((at(id).keys.count(0 /* note */) > 0) ? get_t_item_note(id) : std::string("none"))' and typ == ("text",)
        with pytest.raises(ValueError, match="if gives a text on one side and a int on the other"):
            x.expr({"call": "if", "args": [{"lit": True}, {"lit": "a"}, {"lit": 1}]}, ENV, "t")
        with pytest.raises(ValueError, match="if takes a condition first"):
            x.expr({"call": "if", "args": [{"lit": "no"}, {"lit": "a"}, {"lit": "b"}]}, ENV, "t")

    def test_members_of_an_enum_are_its_values_in_order_made_once(self, x):
        code, typ = x.expr({"call": "members", "args": [{"path": ["status"]}]}, ENV, "t")
        assert code == ('[]() -> const std::vector<std::string>& { static const std::vector<std::string> v = '
                        'std::vector<std::string>{std::string("draft"), std::string("approved")}; return v; }()')
        assert typ == ("list", "list<text>")
        with pytest.raises(ValueError, match="members takes the name of an enum of t"):
            x.expr({"call": "members", "args": [{"path": ["item"]}]}, ENV, "t")


class TestCallsMatches:
    def test_a_number_matches_as_its_json_as_the_engine_dumps_it(self, small):
        from driftdomain.ir.model import Model

        small["domains"][0]["entities"][0]["attributes"].append({"name": "depth", "type": "int", "optional": True, "rules": []})
        model = Model(small)
        code, _ = Expressions(model, Members(model)).expr(
            {"call": "matches", "args": [{"path": ["depth"]}, {"lit": "^[0-9]+$"}]}, ENV, "t")
        assert code == ('std::regex_search(drift::dd::store::Ojson(get_t_item_depth(id)).dump(), '
                        '[]() -> const std::regex& { static const std::regex r(std::string("^[0-9]+$")); return r; }())')


class TestCallsOutside:
    """outside(x.a) (DS-1109): what an attribute typed an enum, or a list or set of one, writes outside its enum, read from
    the instance the loader kept it on; any other attribute, or anything that is no attribute, is refused."""
    ENV = {"v": ("v_v", "t:item"), "": ("v_v", "t:item")}

    @pytest.fixture
    def marked(self, small):
        from driftdomain.ir.model import Model

        small["domains"][0]["entities"][0]["attributes"].append({"name": "marks", "type": "set<status>", "optional": True, "rules": []})
        return Model(small)

    def call(self, model, *args):
        return Expressions(model, Members(model)).calls.call({"call": "outside", "args": list(args)}, self.ENV, "t")

    def test_an_enum_or_a_set_of_one_reads_what_the_loader_kept(self, marked):
        assert self.call(marked, {"path": ["v", "status"]}) == ('outside_of(v_v, "status")', ("list", "list<text>"))
        assert self.call(marked, {"path": ["v", "marks"]}) == ('outside_of(v_v, "marks")', ("list", "list<text>"))
        assert self.call(marked, {"path": ["status"]}) == ('outside_of(v_v, "status")', ("list", "list<text>"))

    @pytest.mark.parametrize("arg", [{"path": ["v", "note"]}, {"path": ["v", "tags"]}, {"path": ["v", "uses"]}, {"path": ["v"]},
                                     {"lit": "status"}])
    def test_any_other_is_refused(self, marked, arg):
        with pytest.raises(ValueError, match="outside takes an attribute typed an enum or a list or set of one"):
            self.call(marked, arg)
