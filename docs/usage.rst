.. default-domain:: bash

Usage
=====

Print Help & Usage
~~~~~~~~~~~~~~~~~~

.. code-block:: bash

	$ uprov
	$ uprov -h
	$ uprov --help

Create New Partitioned File
~~~~~~~~~~~~~~~~~~~~~~~~~~~

- <number>G - for gigabytes
- <number>M - for megabytes
- <number>K - for kilobytes
- <number>  - for bytes

.. code-block:: bash

	$ uprov -f some-file.img -c part-file.txt -s 512M
	$ uprov --file some-file.img --config part-file.txt --size 16G

Repartition File
~~~~~~~~~~~~~~~~

.. code-block:: bash

	$ uprov -f some-file.img -c part-file.txt
	$ uprov --file some-file.img --config part-file.txt


Resize Final Partition
~~~~~~~~~~~~~~~~~~~~~~

.. code-block:: bash

	$ uprov -f /dev/sda -r
	$ uprov --file /dev/sda --resize-last
