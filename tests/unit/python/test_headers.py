from driftdomain.ir.headers import Headers

__covers__ = (Headers,)


class TestHeaders:
    def test_one_header_per_enum_and_per_entity(self, model):
        assert sorted(Headers(model).files()) == ["t/Item.hpp", "t/Special.hpp", "t/Status.hpp"]

    def test_an_entity_is_a_struct_of_its_attributes_with_their_defaults(self, model):
        text = Headers(model).files()["t/Item.hpp"]
        assert "struct Item {" in text and "  std::string name;" in text
        assert "  Status status = Status::draft;" in text
        assert "  std::optional<std::string> note;" in text
        assert '#include "t/Status.hpp"' in text
        assert "uses" not in text  # a ref lives in the store, never in the struct

    def test_a_descendant_derives_from_its_parent_and_has_no_name_of_its_own(self, model):
        text = Headers(model).files()["t/Special.hpp"]
        assert "struct Special : ::t::Item {" in text and '#include "t/Item.hpp"' in text
        assert "std::string name;" not in text

    def test_an_enum_is_an_enum_class_of_its_values(self, model):
        assert "enum class Status {\n  draft,\n  approved\n};" in Headers(model).files()["t/Status.hpp"]
