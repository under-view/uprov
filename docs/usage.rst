.. default-domain:: bash

Usage
=====

Print Help & Usage
~~~~~~~~~~~~~~~~~~

.. code-block:: bash

	$ uprov
	$ uprov --help

Create New Partitioned File
~~~~~~~~~~~~~~~~~~~~~~~~~~~

- <number>G - for gigabytes
- <number>M - for megabytes
- <number>K - for kilobytes
- <number>  - for bytes

.. code-block:: bash

	$ uprov --file some-file.img --config part-file.txt --size 16G
	$ uprov --file some-file.img --config part-file.txt --size 512M

Resize Final Partition
~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: bash

	$ uprov --file some-file.img --resize-last
	$ uprov --file some-file.img -r
