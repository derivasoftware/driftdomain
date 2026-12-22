import re

import pytest

from driftdomain.ir.clayer import CLayer
from driftdomain.ir.generator import Generator
from driftdomain.ir.model import Model

__covers__ = (CLayer,)


class TestCLayer:
    def test_the_layer_is_a_header_and_a_source_written_only_when_a_prefix_is_given(self, model):
        assert sorted(CLayer(model, "t").files()) == ["dd_c.cpp", "t.h"]
        assert "dd_c.cpp" not in Generator(model, "t.ir.json").files()
        assert {"dd_c.cpp", "t.h"} <= set(Generator(model, "t.ir.json", c_api="t").files())

    def test_each_kind_field_ref_and_inverse_has_its_number_and_none_is_zero(self, model):
        numbers = CLayer(model, "t").constants()
        assert numbers["KIND"] == {"T_KIND_ITEM": 1, "T_KIND_SPECIAL": 2}
        assert numbers["FIELD"]["T_FIELD_NOTE"] == model.key("note") + 1
        assert numbers["REF"] == {"T_REF_USES": model.key("uses") + 1}
        assert numbers["INVERSE"] == {"T_INVERSE_USED_BY": 1}

    def test_every_function_declared_is_defined_and_ends_in_a_status(self, model):
        files = CLayer(model, "t").files()
        declared = set(re.findall(r"^T_API t_status (t_\w+)\(", files["t.h"], re.M))
        defined = set(re.findall(r"^t_status (t_\w+)\(", files["dd_c.cpp"], re.M))
        assert declared == defined and {"t_create", "t_delete", "t_load", "t_check", "t_targets", "t_sources"} <= declared
        assert files["dd_c.cpp"].count("return t_store::run(store, [&](auto& s) {") == len(defined)
        assert "{p}" not in files["t.h"] + files["dd_c.cpp"] and "{P}" not in files["t.h"] + files["dd_c.cpp"]

    def test_two_names_c_spells_alike_are_refused(self, small):
        small["domains"][0]["entities"][0]["attributes"] += [
            {"name": "per-unit", "type": "int", "optional": True, "rules": []}, {"name": "per_unit", "type": "int", "optional": True, "rules": []}]
        with pytest.raises(ValueError, match="per-unit and per_unit are both T_FIELD_PER_UNIT in the C layer"):
            CLayer(Model(small), "t").files()

    def test_a_kind_of_another_domain_is_named_with_its_domain(self, small):
        other = {"name": "u", "enums": [], "traits": [], "checks": [],
                 "entities": [{"name": "item", "parent": "t:item", "traits": [], "attributes": [], "refs": [], "rules": []}]}
        small["domains"].append(other)
        assert "T_KIND_U_ITEM" in CLayer(Model(small), "t").constants()["KIND"]

    @pytest.mark.parametrize("prefix", ["", "Shop", "9lives", "my-shop"])
    def test_a_prefix_that_opens_no_c_name_is_refused(self, model, prefix):
        with pytest.raises(ValueError, match="opens no C name"):
            CLayer(model, prefix)
