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

    def test_a_text_is_a_string_expression_with_its_quotes_escaped(self):
        assert Names.string('say "hi"') == 'std::string("say \\"hi\\"")'
