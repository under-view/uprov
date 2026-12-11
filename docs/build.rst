.. _build uprov:

Build uprov
============

Dependencies
~~~~~~~~~~~~

For better dependency version control underview builds all packages required from source.

=========================
Acquire Yocto Project SDK
=========================

Pre-built SDK may be found in `libudo releases`_.

=======================
Build Yocto Project SDK
=======================

**Creating Docker Container**

.. code-block:: bash

	$ git clone https://github.com/under-view/ubuild-docker-images.git

	$ docker build --no-cache \
               --tag "yp-ubuntu-24:latest" \
               --build-arg "HOST_UID=$(id -u)" \
               --build-arg "HOST_GID=$(id -g)" \
               $(pwd)/containers/yocto-project/ubuntu-24.04

**Enter Docker Container**

.. code-block:: bash

	$ echo > enter-container.sh <<EOF
	#!/bin/bash

	export DOCKER_IMAGE_NAME="yp-ubuntu-24:latest"
	export WORKSPACE="$(pwd)/udoo-bolt"
	mkdir -p $WORKSPACE
	docker compose -f ubuild-docker-images/composes/default-compose.yaml run --rm development
	EOF

	$ chmod +x enter-container.sh
	$ ./enter-container.sh

**Setting up environment in container**

.. code-block:: bash

	# Cloning repos
	$ curl "https://storage.googleapis.com/git-repo-downloads/repo" > repo
	$ chmod a+x repo

	$ ./repo init -u https://github.com/under-view/meta-udoo-bolt -b master -m sources.xml
	$ ./repo sync

**Building the SDK**

.. code-block:: bash

	$ setup-oe-env emmc

	# Emmc wic may be built standalone
	$ bitbake underview-devel

	# SDK may be found in
	tmp/deploy/sdk as a .sh file

Meson
~~~~~

=======
Options
=======

All options/features are disabled by default.

.. code-block::
	:linenos:

	c_std=c11
	buildtype=release
	default_library=shared
	tests=true           # Default [false]
	docs=true            # Default [false]
	file-offset-bits=32  # Default [64]

======================
Build/Install (Normal)
======================

.. code-block::

	$ meson setup [options] build
	$ ninja install -C build

.. code-block::

	$ meson setup \
		-Dtests="true" \
		-Ddocs="false" \
		-Dfile-offset-bits=64 \
		build
	$ ninja install -C build

===================
Build/Install (SDK)
===================

.. code-block::

	# Yocto Project SDK Builds
	$ meson setup \
		--prefix="${SDKTARGETSYSROOT}/usr" \
		--libdir="${SDKTARGETSYSROOT}/usr/${OECORE_BASELIB}" \
		[options] \
		build
	$ ninja install -C build

.. code-block::

	$ meson setup \
		--prefix="${SDKTARGETSYSROOT}/usr" \
		--libdir="${SDKTARGETSYSROOT}/usr/${OECORE_BASELIB}" \
		-Dtests="true" \
		-Ddocs="false" \
		-Dfile-offset-bits=64 \
		build
	$ ninja install -C build

=======
Include
=======

.. code-block::
	:linenos:

	project('name', 'c')

	uprov_dep = dependency('uprov', required : true)

	executable('exe', 'src/main.c', dependencies : uprov_dep)

.. code-block::
	:linenos:

	#include <uprov/uprov.h>

Documentation (Sphinx)
~~~~~~~~~~~~~~~~~~~~~~

uprov uses sphinx framework for documentation. Primarily utilizing `The C Domain`_.

https://www.sphinx-doc.org/en/master/man/sphinx-build.html

============
Dependencies
============

- python3-pip

	- Install sphinx and dependencies.

	.. code-block:: bash

		# If you have the yocto SDK and have
		# sourced the environment setup script.
		# This part may be skipped.
		$ sudo pip3 install -r docs/requirements.txt

- Yocto SDK

==========
Build Docs
==========

.. code-block::

	$ git clone https://github.com/under-view/uprov.git
	$ cd uprov

	# If no build directory exists
	$ meson setup -Ddocs=true build

	# If build directory exists
	$ meson configure -Ddocs=true build

	$ ninja docs -C build

.. _ubuild-depends: https://github.com/under-view/ubuild-depends
.. _ubuild-depends (dependencies): https://github.com/under-view/ubuild-depends#dependencies
.. _ubuild-depends (releases): https://github.com/under-view/ubuild-depends/releases
.. _The C Domain: https://www.sphinx-doc.org/en/master/usage/restructuredtext/domains.html#the-c-domain
.. _libudo releases: https://github.com/under-view/libudo/releases
