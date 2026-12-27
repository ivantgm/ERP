#pragma once

#include <wx/string.h>
#include <vector>

// Comandos que preenchem as tabelas cest, ipi, pis_cofins e aliquota_icms_uf, em SQLite e MySQL.
// A ncm precisa ja estar preenchida.
std::vector<wxString> SqlInserirImpostos(void);
