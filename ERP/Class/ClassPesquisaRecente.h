#pragma once

#include "ClassRegistro.h"

// Ultimas pesquisas de quem entrou no ERP, em uma tela, da mais nova para a mais
// antiga. Ficam no ClassRegistro. As falhas sao informadas por DatabaseException.
class ClassPesquisaRecente
{
public:
    // "tela" e o nome da classe da tela de pesquisa.
    ClassPesquisaRecente(const ClassDatabase& database, const wxString& tela);

    // A vazia, que traz todos os registros, so aparece se foi a ultima.
    std::vector<wxString> Ler(void);

    // Poe o texto no comeco e devolve a lista como ficou. Se ele ja estava, sem
    // diferenciar maiusculas nem acentos, so muda de lugar.
    std::vector<wxString> Guardar(const wxString& texto);

private:
    ClassRegistro registro;
};
