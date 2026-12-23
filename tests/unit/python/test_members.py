from driftdomain.ir.members import Members

__covers__ = (Members,)


class TestMembers:
    def test_a_member_is_kept_once_by_its_declaration(self, model):
        m = Members(model)
        m.add("f", "body", "void f();")
        m.add("f", "other body", "void f();")
        assert (m.decls, m.helpers) == (["void f();"], ["body"])

    def test_a_getter_skips_an_absent_value_and_unwraps_an_optional(self, model):
        m = Members(model)
        item = model.kinds["t:item"]
        name = m.getter(item, model.attribute("t:item", "note"))
        assert name == "get_t_item_note"
        assert "throw drift::dd::store::Skip{};" in m.helpers[0] and "return *o->note;" in m.helpers[0]

    def test_an_accessor_sees_every_kind_that_descends(self, model):
        name, body, decl = Members(model).accessor(model.kinds["t:item"])
        assert name == "as_t_item" and "case 0:" in body and "case 1:" in body
        assert decl == "const ::t::item* as_t_item(int id) const;"
