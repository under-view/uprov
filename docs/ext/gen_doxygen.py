# -- Generate Doxygen XML automatically on build (useful for ReadTheDocs / CI) --------
def gen_doxygen_xml(app):
    import os
    import subprocess
    from pathlib import Path

    project = app.config.project
    project_root = app.srcdir

    # Bit of a hack to get arround
    # pytest and sphinx-build.
    if 'docs' in app.srcdir:
        project_root = app.srcdir.parent

    for path in Path(app.srcdir).rglob('Doxyfile.in'):
        if path.is_file():
            doxyfile_input = path
            break

    doxyfile_output = Path('%s/Doxyfile' % (app.outdir))

    replace_values = {
        "@PROJECT_NAME@" : f'{project}',
        "@PROJECT_ROOT@" : f'{project_root}',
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
