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
        assert numbers["KIND"] == {"T_KIND_item": 1, "T_KIND_special": 2}
        assert numbers["FIELD"]["T_FIELD_note"] == model.key("note") + 1
        assert numbers["REF"] == {"T_REF_uses": model.key("uses") + 1}
        assert numbers["INVERSE"] == {"T_INVERSE_used_by": 1}

    def test_every_function_declared_is_defined_and_ends_in_a_status(self, model):
        files = CLayer(model, "t").files()
        declared = set(re.findall(r"^T_API t_status (t_\w+)\(", files["t.h"], re.M))
        defined = set(re.findall(r"^t_status (t_\w+)\(", files["dd_c.cpp"], re.M))
        assert declared == defined and {"t_create", "t_delete", "t_load", "t_check", "t_targets", "t_sources"} <= declared
        assert files["dd_c.cpp"].count("return t_store::run(store, [&](auto& s) {") == len(defined)
        assert "{p}" not in files["t.h"] + files["dd_c.cpp"] and "{P}" not in files["t.h"] + files["dd_c.cpp"]

    def test_a_constant_ends_in_the_name_every_face_has(self, small):
        domain = small["domains"][0]
        domain["entities"][1]["name"] = "stock.Delivery-round"
        domain["entities"][1]["attributes"] = [{"name": n, "type": "int", "optional": True, "rules": []} for n in ("unitPrice", "class")]
        numbers = CLayer(Model(small), "t").constants()
        assert "T_KIND_Delivery_round" in numbers["KIND"] and {"T_FIELD_unitPrice", "T_FIELD_class_"} <= set(numbers["FIELD"])

    @pytest.mark.parametrize("prefix", ["", "Shop", "9lives", "my-shop"])
    def test_a_prefix_that_opens_no_c_name_is_refused(self, model, prefix):
        with pytest.raises(ValueError, match="opens no C name"):
            CLayer(model, prefix)
