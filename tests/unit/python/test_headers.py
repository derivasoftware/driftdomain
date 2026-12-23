from driftdomain.ir.headers import Headers

__covers__ = (Headers,)


class TestHeaders:
    def test_one_header_per_enum_and_per_entity(self, model):
        assert sorted(Headers(model).files()) == ["t/item.hpp", "t/special.hpp", "t/status.hpp"]

    def test_an_entity_is_a_struct_of_its_attributes_with_their_defaults(self, model):
        text = Headers(model).files()["t/item.hpp"]
        assert "struct item {" in text and "  std::string name;" in text
        assert "  ::t::status status = ::t::status::draft;" in text
        assert "  std::optional<std::string> note;" in text
        assert '#include "t/status.hpp"' in text
        assert "uses" not in text  # a ref lives in the store, never in the struct

    def test_a_descendant_derives_from_its_parent_and_has_no_name_of_its_own(self, model):
        text = Headers(model).files()["t/special.hpp"]
        assert "struct special : ::t::item {" in text and '#include "t/item.hpp"' in text
        assert "std::string name;" not in text

    def test_an_enum_is_an_enum_class_of_its_values(self, model):
        assert "enum class status {\n  draft,\n  approved\n};" in Headers(model).files()["t/status.hpp"]


class TestHeadersName:
    def test_a_struct_carries_its_instances_name_unless_its_tree_declares_an_attribute_called_name(self, small):
        """DS-1363: the metadomain's kinds have a name attribute; two members of that name would not compile."""
        from driftdomain.ir.headers import Headers
        from driftdomain.ir.model import Model

        model = Model(small)
        assert model.named(model.kinds["t:special"]) and "  std::string name;" in Headers(model).files()["t/item.hpp"]
        small["domains"][0]["entities"][1]["attributes"].append({"name": "name", "type": "text", "optional": True, "rules": []})
        model = Model(small)
        assert not model.named(model.kinds["t:item"])
        files = Headers(model).files()
        assert "std::string name;" not in files["t/item.hpp"] and "std::optional<std::string> name;" in files["t/special.hpp"]
