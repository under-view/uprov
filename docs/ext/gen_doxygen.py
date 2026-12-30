# -- Generate Doxygen XML automatically on build (useful for ReadTheDocs / CI) --------
def gen_doxygen_xml(app):
    import os
    import subprocess
    from pathlib import Path

    project = app.config.project

    src_folder = Path(app.srcdir).resolve().parent
    doxyfile_input = Path('%s/Doxyfile.in' % (app.srcdir))
    doxyfile_output = Path('%s/Doxyfile' % (app.outdir))

    replace_values = {
        "@PROJECT_NAME@" : f'{project}',
        "@PROJECT_ROOT@" : f'{src_folder}',
        "@OUTPUT_DIRECTORY@" : f'{app.outdir}',
    }

    data = doxyfile_input.read_text(encoding="utf-8")

    for key, value in replace_values.items():
        data = data.replace(key, value)

    doxyfile_output.write_text(data, encoding="utf-8")
    subprocess.run(["doxygen", "Doxyfile"], cwd=app.outdir, check=True)

    # -- Integrate Doxygen XML file -------------------------------------------------
    app.config.breathe_projects = {
        f'{project}': os.path.join(app.outdir, 'xml')
    }

    app.config.breathe_default_project = f'{project}'
