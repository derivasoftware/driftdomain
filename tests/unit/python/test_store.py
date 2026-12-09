import pytest

from driftdomain.ir.model import Model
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

    def test_an_abstract_kinds_case_refuses_its_instance_as_the_engine_and_a_derived_kinds_loads(self, model):
        model.kinds["t:item"].abstract = True
        source = Store(model).files()["dd_store.cpp"]
        assert ('case 0: throw std::runtime_error("instance " + in.name + " is of " + kind + ", which is abstract: an instance is '
                'of a kind derived from it");') in source
        assert "case 1: t_t_special.emplace_back();" in source


class TestStoreRenames:
    def test_the_store_carries_each_domains_renames_of_core_findings(self):
        import json
        import pathlib

        from driftdomain.ir.generator import Generator
        from driftdomain.ir.model import Model

        ir = json.loads((pathlib.Path(__file__).parents[2] / "fixtures" / "engine" / "forms.ir.json").read_text())
        model = Model(ir)
        assert model.renames == {("driftspec", "E-ATTR-TYPE"): ("W-FIELD-VALUE", "warning")}
        files = Generator(model, "forms.ir.json").files()
        source = next(v for k, v in files.items() if k.endswith("dd_store.cpp"))
        assert 'renames = {{{"driftspec", "E-ATTR-TYPE"}, {"W-FIELD-VALUE", "warning"}}};' in source


class TestStoreReserve:
    def test_load_sizes_every_container_once_before_the_document_loads(self, model):
        source = Store(model).files()["dd_store.cpp"]
        sized = source.index("  instances.reserve(all.size());")
        assert sized < source.index('  for (const auto& j : all) {\n    Instance in;')  # the load, after the sizing
        assert "    t_t_item.reserve(per[0]);" in source and "    t_t_special.reserve(per[1]);" in source
        assert "  rel_t_item_uses.reserve(all.size());" in source


class TestStoreSeverities:
    def test_load_holds_the_severities_the_domains_declare(self, small):
        small["domains"][0]["severities"] = [{"name": "error", "fails": True, "kept_apart": False, "editor": "error"},
                                             {"name": "coverage", "fails": False, "kept_apart": True, "editor": "information"}]
        source = Store(Model(small)).files()["dd_store.cpp"]
        assert '  severities = {{"coverage", {false, true}}, {"error", {true, false}}};' in source

    def test_a_severity_declared_twice_differently_is_refused(self, small):
        small["domains"][0]["severities"] = [{"name": "error", "fails": True}, {"name": "error", "fails": False}]
        with pytest.raises(ValueError, match="severity error is declared twice, differently"):
            Model(small)

    def test_a_severity_declared_twice_with_another_editor_or_a_flag_that_is_no_bool_is_refused(self, small):
        small["domains"][0]["severities"] = [{"name": "error", "fails": True, "editor": "error"},
                                             {"name": "error", "fails": True, "editor": "warning"}]
        with pytest.raises(ValueError, match="severity error is declared twice, differently"):
            Model(small)
        small["domains"][0]["severities"] = [{"name": "error", "fails": "yes"}]
        with pytest.raises(ValueError, match="severity error: fails is not a bool"):
            Model(small)
