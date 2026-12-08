from driftdomain.ir.store import Store

__covers__ = (Store,)


class TestStore:
    def test_the_store_is_a_header_and_a_source(self, model):
        assert sorted(Store(model).files()) == ["dd_store.cpp", "dd_store.hpp"]

    def test_the_header_declares_a_table_per_kind_a_relation_per_ref_and_every_member(self, model):
        header = Store(model).files()["dd_store.hpp"]
        assert "  std::vector<::t::Item> t_t_item;" in header and "  drift::dd::store::Relation rel_t_item_uses;" in header
        assert "  void check_0();" in header and "  const ::t::Item* as_t_item(int id) const;" in header

    def test_the_source_has_no_anonymous_namespace(self, model):
        source = Store(model).files()["dd_store.cpp"]
        assert "namespace {" not in source and "static bool parse_0(" in source
        assert 'case 1: t_t_special.emplace_back();' in source
