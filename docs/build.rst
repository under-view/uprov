.. _build uprov:

Build uprov
============

Dependencies
~~~~~~~~~~~~

For better dependency version control underview builds all packages required from source.

=======================
Underview Build Depends
=======================

See `ubuild-depends (dependencies)`_ to get going. For this repo
you only need the system dependencies.

.. code-block::

	$ git clone https://github.com/under-view/ubuild-depends.git
	$ source setenvars.sh

=================
Yocto Project SDK
=================

Download SDK from `ubuild-depends (releases)`_

.. code-block::

	$ ./x86_64-0.1.0-underview.sh
	sdk # Folder to place libs
	$ source environment-setup-zen1-underview-linux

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
