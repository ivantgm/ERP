#pragma once

#include "ClassInutilizacao.h"
#include "FrameBasico.h"
#include <memory>

class Grid;

// Os numeros que ficaram sem uso em uma empresa, com a causa e o prazo de cada faixa. Daqui eles sao inutilizados ou registrados, um a um ou
// varios de uma vez, pela FrameRegistrarNumeros. ShowModal() devolve wxID_OK se algum foi.
class FrameNumerosSemUso : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException.
    FrameNumerosSemUso(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& empresa, const wxString& nome);

private:
    std::shared_ptr<ClassDatabase> database;
    const wxString empresa;
    std::vector<ClassInutilizacao::Faixa> faixas; // na ordem da tabela
    const wxString uf;
    bool dispensa = false;
    bool registrou = false;
    Grid* m_grid;
    wxStaticText* m_lblAviso;

    void Procurar(void);
    void Registrar(const std::vector<ClassInutilizacao::Faixa>& quais);
    void Fechar(void) { EndModal(registrou ? wxID_OK : wxID_CANCEL); }
};
