#pragma once

#include <wx/string.h>

// Comandos que preenchem as tabelas uf e municipio, em SQLite e MySQL.
wxString SqlInserirEstados(void);
wxString SqlInserirMunicipios(void);
