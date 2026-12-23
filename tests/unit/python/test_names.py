import pytest

from driftdomain.ir.names import Names

__covers__ = (Names,)


class TestNames:
    def test_a_dashed_name_is_written_in_pascal_case(self):
        assert Names.pascal("delivery-round") == "DeliveryRound"

    def test_an_identifier_takes_underscores_and_avoids_keywords_and_leading_digits(self):
        assert Names.ident("behaviour-of") == "behaviour_of"
        assert Names.ident("class") == "class_"
        assert Names.ident("concept") == "concept_"  # C++20's (DS-1376)
        assert Names.ident("requires") == "requires_"
        assert Names.ident("2nd") == "_2nd"

    @pytest.mark.parametrize(("name", "said"), [
        ("unit-price", "unit_price"), ("unitPrice", "unitPrice"), ("per_unit", "per_unit"), ("2d", "_2d"), ("name", "name"), ("kind", "kind"),
        ("store", "store"), ("class", "class_"), ("import", "import_"), ("None", "None_"), ("function", "function_"), ("mro", "mro_"),
        ("constructor", "constructor_"), ("__init__", "__init___"), ("Store", "Store"), ("text", "text"), ("string", "string")])
    def test_a_member_is_its_dd_name_and_a_word_any_language_keeps_takes_an_underscore(self, name, said):
        assert Names.member(name) == said

    @pytest.mark.parametrize(("name", "said"), [
        ("orders.order-line", "order_line"), ("OrderLine", "OrderLine"), ("a.b.item", "item"), ("class", "class_"), ("Store", "Store_"), ("text", "text_"),
        ("Entity", "Entity_"), ("string", "string_"), ("status", "status")])
    def test_a_type_is_its_dd_name_without_its_modules_and_apart_from_the_faces_own(self, name, said):
        assert Names.type(name) == said

    def test_names_that_would_be_one_are_alike(self):
        assert Names.alike("unit-price") == Names.alike("unit_price_") != Names.alike("unitPrice")

    def test_a_text_is_a_string_expression_with_its_quotes_escaped(self):
        assert Names.string('say "hi"') == 'std::string("say \\"hi\\"")'
