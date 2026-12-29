TEMPLATE = subdirs
CONFIG += ordered
SUBDIRS = repository database permissions
repository.file = ProductRepositorySmoke.pro
database.file = DatabaseManagerSmoke.pro
permissions.file = AuthenticationPermissionSmoke.pro
